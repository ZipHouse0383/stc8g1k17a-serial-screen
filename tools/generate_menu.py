#!/usr/bin/env python3
"""Validate menu JSON and deterministically generate the C51 configuration."""

import argparse
import json
import math
import os
import re
import struct
import sys
import tempfile
import zlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
ID_RE = re.compile(r"^[a-z][a-z0-9_]*$")
KEY_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_.-]*$")
ITEM_TYPES = {"submenu", "numeric", "text", "button", "measurement"}
VALUE_TYPES = {"int16": (2, -32768, 32767), "int32": (4, -2147483648, 2147483647), "float32": (4, None, None)}
HANDLERS = {
    "oled_contrast": ("PARAM_HANDLER_OLED_CONTRAST", "int16", 0, 255),
    "oled_oscfreq": ("PARAM_HANDLER_OLED_OSCFREQ", "int16", 0, 15),
    "oled_inverse": ("PARAM_HANDLER_OLED_INVERSE", "int16", 0, 1),
    "oled_page8mask": ("PARAM_HANDLER_OLED_PAGE8MASK", "int16", 0, 1),
    "render_animation_factor": ("PARAM_HANDLER_ANIMATION_FACTOR", "int16", 2, 16),
    "render_frame_interval": ("PARAM_HANDLER_FRAME_INTERVAL", "int16", 1, 50),
}
TOP_LEVEL_KEYS = {"version", "root"}
ROOT_KEYS = {"id", "title", "items"}
COMMON_ITEM_KEYS = {"id", "type", "title"}
ITEM_KEYS = {
    "submenu": COMMON_ITEM_KEYS | {"items"},
    "numeric": COMMON_ITEM_KEYS | {
        "valueType", "default", "min", "max", "target", "persist", "key", "handler",
    },
    "button": COMMON_ITEM_KEYS | {"command"},
    "text": COMMON_ITEM_KEYS,
    "measurement": COMMON_ITEM_KEYS,
}


class ConfigError(ValueError):
    pass


def fail(path, message):
    raise ConfigError(f"{path}: {message}")


def reject_unknown_fields(obj, allowed, path):
    for key in obj:
        if key not in allowed:
            fail(f"{path}.{key}", "未知字段")


def printable(value, path, max_len=None, allow_empty=False):
    if not isinstance(value, str):
        fail(path, "必须是字符串")
    if not allow_empty and not value:
        fail(path, "不能为空")
    if any(ord(ch) < 0x20 or ord(ch) > 0x7E for ch in value):
        fail(path, "只能包含可打印 ASCII 字符")
    if max_len is not None and len(value) > max_len:
        fail(path, f"长度不能超过 {max_len}")
    return value


def number(value, value_type, path):
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        fail(path, "必须是数值")
    if not math.isfinite(value):
        fail(path, "必须是有限数值")
    size, low, high = VALUE_TYPES[value_type]
    if value_type != "float32":
        if not isinstance(value, int):
            fail(path, f"{value_type} 必须是整数")
        if value < low or value > high:
            fail(path, f"超出 {value_type} 范围")
    else:
        try:
            packed = struct.pack(">f", value)
            if not math.isfinite(struct.unpack(">f", packed)[0]):
                fail(path, "超出 float32 范围")
        except OverflowError:
            fail(path, "超出 float32 范围")
    return value


def storage_label(item_id):
    return zlib.crc32(item_id.encode("ascii")) % 254 + 1


def validate(raw):
    if not isinstance(raw, dict):
        fail("$", "顶层必须是对象")
    version = raw.get("version")
    if type(version) is not int or version != 1:
        fail("$.version", "当前只支持版本 1")
    reject_unknown_fields(raw, TOP_LEVEL_KEYS, "$")
    root = raw.get("root")
    if not isinstance(root, dict):
        fail("$.root", "必须是对象")
    reject_unknown_fields(root, ROOT_KEYS, "$.root")
    root_id = root.get("id")
    if not isinstance(root_id, str) or not ID_RE.fullmatch(root_id):
        fail("$.root.id", "必须匹配 [a-z][a-z0-9_]*")
    printable(root.get("title"), "$.root.title", 20)
    if not isinstance(root.get("items"), list) or not root["items"]:
        fail("$.root.items", "必须是非空数组")

    ids = {root_id}
    keys = set()
    labels = {}
    persist_flags = {}
    storage_labels = {}
    flat = []
    menus = []
    measurement_count = 0

    def walk(items, path, parent_id):
        nonlocal measurement_count
        menus.append((parent_id, items))
        for index, item in enumerate(items):
            item_path = f"{path}[{index}]"
            if not isinstance(item, dict):
                fail(item_path, "必须是对象")
            item_id = item.get("id")
            if not isinstance(item_id, str) or not ID_RE.fullmatch(item_id):
                fail(item_path + ".id", "必须匹配 [a-z][a-z0-9_]*")
            if item_id in ids:
                fail(item_path + ".id", "ID 必须全局唯一")
            ids.add(item_id)
            item_type = item.get("type")
            if item_type not in ITEM_TYPES:
                fail(item_path + ".type", "未知项目类型")
            printable(item.get("title"), item_path + ".title", 20)

            if item_type == "submenu":
                children = item.get("items")
                if not isinstance(children, list) or not children:
                    fail(item_path + ".items", "子菜单必须包含项目")
            else:
                if "items" in item:
                    fail(item_path + ".items", "只有子菜单可以包含 items")
                children = None
            reject_unknown_fields(item, ITEM_KEYS[item_type], item_path)
            flat.append(item)

            if item_type == "submenu":
                walk(children, item_path + ".items", item_id)

            if item_type == "numeric":
                value_type = item.get("valueType")
                if value_type not in VALUE_TYPES:
                    fail(item_path + ".valueType", "必须是 int16、int32 或 float32")
                default = number(item.get("default"), value_type, item_path + ".default")
                minimum = number(item["min"], value_type, item_path + ".min") if "min" in item else None
                maximum = number(item["max"], value_type, item_path + ".max") if "max" in item else None
                if minimum is not None and maximum is not None and minimum > maximum:
                    fail(item_path, "min 不能大于 max")
                if minimum is not None and default < minimum:
                    fail(item_path + ".default", "不能小于 min")
                if maximum is not None and default > maximum:
                    fail(item_path + ".default", "不能大于 max")
                target = item.get("target")
                if target not in ("host", "local"):
                    fail(item_path + ".target", "必须是 host 或 local")
                persist = item.get("persist", target == "local")
                if not isinstance(persist, bool):
                    fail(item_path + ".persist", "必须是布尔值")
                persist_flags[item_id] = persist
                if target == "host":
                    key = printable(item.get("key"), item_path + ".key", 40)
                    if not KEY_RE.fullmatch(key):
                        fail(item_path + ".key", "格式无效")
                    if key in keys:
                        fail(item_path + ".key", "发送 key 必须唯一")
                    keys.add(key)
                    if "handler" in item:
                        fail(item_path + ".handler", "host 参数不能设置 handler")
                else:
                    handler = item.get("handler")
                    if handler not in HANDLERS:
                        fail(item_path + ".handler", "不在本地处理器白名单中")
                    _, handler_type, handler_min, handler_max = HANDLERS[handler]
                    if value_type != handler_type:
                        fail(item_path + ".valueType", f"{handler} 只支持 {handler_type}")
                    if minimum is None or minimum < handler_min:
                        fail(item_path + ".min", f"{handler} 的 min 必须在 {handler_min}..{handler_max} 内")
                    if maximum is None or maximum > handler_max:
                        fail(item_path + ".max", f"{handler} 的 max 必须在 {handler_min}..{handler_max} 内")
                    if "key" in item:
                        fail(item_path + ".key", "local 参数不能设置 key")
                if persist:
                    label = storage_label(item_id)
                    if label in labels:
                        fail(item_path + ".id", f"EEPROM 标签与 {labels[label]} 冲突，请更换 ID")
                    labels[label] = item_id
                    storage_labels[item_id] = label
            elif item_type == "button":
                printable(item.get("command"), item_path + ".command", 61)
            elif item_type == "measurement":
                measurement_count += 1

    walk(root["items"], "$.root.items", None)
    if measurement_count != 1:
        fail("$.root", "必须且只能包含一个 measurement 入口")
    return {
        "raw": raw,
        "root": root,
        "flat": flat,
        "menus": menus,
        "persist_flags": persist_flags,
        "storage_labels": storage_labels,
    }


def c_bytes(value, value_type):
    if value_type == "int16":
        data = struct.pack(">h", value)
    elif value_type == "int32":
        data = struct.pack(">l", value)
    else:
        data = struct.pack(">f", value)
    return ", ".join(f"0x{byte:02X}" for byte in data)


def c_string(value):
    return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'


def symbol(item_id):
    return "Menu_" + item_id


def macro(item_id):
    return re.sub(r"[^A-Za-z0-9]", "_", item_id).upper()


def render_header(model):
    numeric = [item for item in model["flat"] if item["type"] == "numeric"]
    first = model["root"]["items"][0]
    lines = [
        "/* Generated by tools/generate_menu.py. DO NOT EDIT. */",
        "#ifndef __MENU_CONFIG_GENERATED_H__",
        "#define __MENU_CONFIG_GENERATED_H__",
        "",
        '#include "menu_item.h"',
        '#include "parameter.h"',
        "",
        f"#define PARAMETER_COUNT {len(numeric)}",
        f"#define PARAMETER_STORAGE_COUNT {max(1, len(numeric))}",
        f"#define GENERATED_MENU_ROOT (&{symbol(first['id'])})",
        "",
    ]
    for index, item in enumerate(numeric):
        lines.append(f"#define PARAM_{macro(item['id'])} {index}")
    lines.append("")
    for item in model["flat"]:
        lines.append(f"extern MenuItem code {symbol(item['id'])};")
    lines.extend([
        "extern ParameterDef code Generated_ParameterDefs[PARAMETER_STORAGE_COUNT];",
        "",
        "#endif",
        "",
    ])
    return "\n".join(lines)


def render_source(model):
    numeric = [item for item in model["flat"] if item["type"] == "numeric"]
    lines = [
        "/* Generated by tools/generate_menu.py. DO NOT EDIT. */",
        '#include "menu_config_generated.h"',
        '#include "menu.h"',
        '#include "menu_modify.h"',
        '#include "serial_screen.h"',
        "",
    ]
    for item in model["flat"]:
        if item["type"] == "button":
            lines.append(f"static char code Command_{macro(item['id'])}[] = {c_string(item['command'])};")
    lines.append("")
    for item in model["flat"]:
        ident = macro(item["id"])
        if item["type"] == "numeric":
            lines.append(f"static void Action_{ident}(void) {{ Menu_Modify_Start(PARAM_{ident}); }}")
        elif item["type"] == "button":
            lines.append(f"static void Action_{ident}(void) {{ Screen_SendCommandCode(Command_{ident}); }}")
        elif item["type"] == "measurement":
            lines.append(f"static void Action_{ident}(void) {{ Screen_OpenMeasurementLocal(); }}")
    lines.append("")
    for parent_id, items in model["menus"]:
        sentinel = "Menu_End_" + (parent_id or model["root"]["id"])
        first = "&" + symbol(items[0]["id"])
        last = "&" + symbol(items[-1]["id"])
        parent = "&" + symbol(parent_id) if parent_id else "0"
        lines.append(f"static MenuItem code {sentinel} = {{\"\", {parent}, 0, {first}, {last}, MENU_ITEM_END, 0}};")
    lines.append("")
    type_macros_item = {
        "submenu": "MENU_ITEM_SUBMENU", "numeric": "MENU_ITEM_NUMERIC", "text": "MENU_ITEM_TEXT",
        "button": "MENU_ITEM_BUTTON", "measurement": "MENU_ITEM_MEASUREMENT",
    }
    for parent_id, items in model["menus"]:
        sentinel = "Menu_End_" + (parent_id or model["root"]["id"])
        for index, item in enumerate(items):
            parent = "&" + symbol(parent_id) if parent_id else "0"
            child = "&" + symbol(item["items"][0]["id"]) if item["type"] == "submenu" else "0"
            next_item = "&" + symbol(items[index + 1]["id"]) if index + 1 < len(items) else "&" + sentinel
            prev_item = "&" + symbol(items[index - 1]["id"]) if index > 0 else "&" + sentinel
            action = f"Action_{macro(item['id'])}" if item["type"] in ("numeric", "button", "measurement") else "0"
            lines.append(
                f"MenuItem code {symbol(item['id'])} = "
                f"{{{c_string(item['title'])}, {parent}, {child}, {next_item}, {prev_item}, {type_macros_item[item['type']]}, {action}}};"
            )
        lines.append("")
    return "\n".join(lines)


def render_parameter_source(model):
    numeric = [item for item in model["flat"] if item["type"] == "numeric"]
    lines = [
        "/* Generated by tools/generate_menu.py. DO NOT EDIT. */",
        '#include "menu_config_generated.h"',
        "",
    ]
    for item in numeric:
        ident = macro(item["id"])
        value_type = item["valueType"]
        lines.append(f"static unsigned char code Default_{ident}[] = {{{c_bytes(item['default'], value_type)}}};")
        if "min" in item:
            lines.append(f"static unsigned char code Min_{ident}[] = {{{c_bytes(item['min'], value_type)}}};")
        if "max" in item:
            lines.append(f"static unsigned char code Max_{ident}[] = {{{c_bytes(item['max'], value_type)}}};")
        if item["target"] == "host":
            lines.append(f"static char code Key_{ident}[] = {c_string(item['key'])};")
    lines.extend(["", "ParameterDef code Generated_ParameterDefs[PARAMETER_STORAGE_COUNT] = {"])
    type_macros = {"int16": "PARAM_TYPE_INT16", "int32": "PARAM_TYPE_INT32", "float32": "PARAM_TYPE_FLOAT32"}
    for item in numeric:
        ident = macro(item["id"])
        flags = []
        if model["persist_flags"].get(item["id"]):
            flags.append("PARAM_FLAG_PERSIST")
        if "min" in item:
            flags.append("PARAM_FLAG_HAS_MIN")
        if "max" in item:
            flags.append("PARAM_FLAG_HAS_MAX")
        flags_text = " | ".join(flags) if flags else "0"
        target = "PARAM_TARGET_HOST" if item["target"] == "host" else "PARAM_TARGET_LOCAL"
        handler = "PARAM_HANDLER_NONE" if item["target"] == "host" else HANDLERS[item["handler"]][0]
        key = f"Key_{ident}" if item["target"] == "host" else "0"
        label = model["storage_labels"].get(item["id"], 0)
        minimum = f"Min_{ident}" if "min" in item else "0"
        maximum = f"Max_{ident}" if "max" in item else "0"
        lines.append(f"    {{{type_macros[item['valueType']]}, {target}, {flags_text}, {handler}, {label}, {key}, Default_{ident}, {minimum}, {maximum}}},")
    if not numeric:
        lines.append("    {0, 0, 0, 0, 0, 0, 0, 0, 0},")
    lines.extend(["};", ""])
    return "\n".join(lines)


def load_model(path):
    try:
        raw = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise ConfigError(str(exc))
    return validate(raw)


def is_stale(path, content):
    try:
        return path.read_bytes() != content.encode("ascii")
    except OSError:
        return True


def atomic_write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temp_name = tempfile.mkstemp(prefix=path.name + ".", dir=str(path.parent))
    try:
        with os.fdopen(fd, "w", encoding="ascii", newline="\n") as stream:
            stream.write(content)
        os.replace(temp_name, path)
    finally:
        if os.path.exists(temp_name):
            os.unlink(temp_name)


def main(argv=None):
    parser = argparse.ArgumentParser()
    parser.add_argument("--config", type=Path, default=ROOT / "config/menu.json")
    parser.add_argument("--header", type=Path, default=ROOT / "inc/menu_config_generated.h")
    parser.add_argument("--source", type=Path, default=ROOT / "src/menu_config_generated.c")
    parser.add_argument("--param-source", type=Path, default=ROOT / "src/parameter_config_generated.c")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args(argv)
    try:
        model = load_model(args.config)
        outputs = {
            args.header: render_header(model),
            args.source: render_source(model),
            args.param_source: render_parameter_source(model),
        }
        if args.check:
            stale = [str(path) for path, content in outputs.items() if is_stale(path, content)]
            if stale:
                print("生成文件已过期: " + ", ".join(stale), file=sys.stderr)
                return 1
            print("配置有效，生成文件为最新状态")
            return 0
        for path, content in outputs.items():
            atomic_write(path, content)
        print("已生成 " + ", ".join(str(path) for path in outputs))
        return 0
    except ConfigError as exc:
        print(f"配置错误: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
