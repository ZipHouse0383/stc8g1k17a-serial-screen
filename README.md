# stc8g1k17a-serial-screen

基于 **STC8G1K17A**（Keil C51）的低功耗串口屏固件：使用 0.96 寸 SSD1306 OLED、两个按键和一路 UART，在本地菜单交互之外，允许外部主控通过 ASCII 行协议控制页面切换、测量文本显示以及读取本地编辑后的参数。

菜单和参数由 `config/menu.json` 唯一定义，经 Python 生成器生成固件所需的 C/H 配置；仓库同时提供一个可直接用浏览器打开的静态 HTML 菜单配置器。

## 特性

- **本地菜单**：支持子菜单、数值参数（`int16` / `int32` / `float32`）、只读文本、命令按钮、测量页入口五种项目。
- **双按键交互**：短按/长按/连发完成菜单浏览和逐位数值编辑，确认时按 JSON 配置范围钳位。
- **菜单动画**：SSD1306 `StartLine` 纵向缓动滚动 + 页缓冲区横向滑动；动画因子和帧间隔可在 `Screen Settings` 中调整并持久化。
- **测量页**：7 行 × 21 列 6x8 ASCII 文本；支持 `refresh` / `append`，超过 7 行自动滚出最旧一行。
- **串口协议**：9600 baud、8N1、可打印 ASCII 行协议，行最长 63 字节；无 ACK、无重试（符合电赛低开销需求）。
- **参数模型**：`host` 业务参数修改后发送 `<key> <value>` 给主控；`local` 参数调用白名单本地处理器（OLED 对比度、反显、7 行遮罩、动画参数等）。
- **逐参数持久化**：`persist: true` 的参数写入 EEPROM 并在启动时恢复；主控 `reset` 只重置 `host` 参数镜像。
- **可视化配置**：`tools/menu_editor.html` 纯静态单页，支持 JSON 导入导出、结构化编辑、实时校验和 7×21 OLED 预览。
- **可重复生成**：`tools/generate_menu.py` 确定性生成配置代码，`--check` 可校验生成结果是否过期。
- **低功耗设计**：系统时钟 24 MHz 经 `CLKDIV` 4 分频到 6 MHz；主循环空闲时进入 IDLE 模式。

## 硬件与接线

主控为 STC8G1K17A（8 引脚封装），OLED 为 0.96 寸 128×64 I2C SSD1306，两个按键低电平触发。完整引脚说明、GPIO 模式、EEPROM 分区与下载注意事项见 [docs/hardware_mapping.md](docs/hardware_mapping.md)。

| MCU 引脚 | 连接 |
| --- | --- |
| P5.4 | Key 1（对地按键，内部上拉） |
| P5.5 | Key 2（对地按键，内部上拉） |
| P3.0 / RxD | USB-TTL 的 TX（MCU UART 接收，同时用于 STC ISP 下载） |
| P3.1 / TxD | USB-TTL 的 RX（MCU UART 发送，同时用于 STC ISP 下载） |
| P3.2 / SCL | OLED I2C SCL |
| P3.3 / SDA | OLED I2C SDA |
| VCC / GND | 3.3 V–5.5 V 供电 / 地 |

## 目录结构

```text
.
├── config/
│   └── menu.json                  # 菜单、参数与持久化策略的唯一配置源
├── docs/
│   ├── hardware_mapping.md        # 引脚、封装与下载/EEPROM 说明
│   ├── serial_screen_protocol.md  # 串口 ASCII 协议与示例
│   └── serial_screen_requirements.md # 需求与验收标准
├── inc/                           # C51 头文件（含生成的 menu_config_generated.h）
├── src/                           # C51 源文件（含生成的配置 .c）
├── tests/
│   ├── test_generate_menu.py      # Python 生成器单元测试
│   └── test_assets_consistency.py # HTML 资源与生成文件一致性测试
├── tools/
│   ├── generate_menu.py           # JSON 校验与 C/H 生成器
│   └── menu_editor.html           # 浏览器静态菜单配置器
├── .eide/                         # EIDE + Keil C51 工程配置
├── stc8g1k17a-serial-screen.code-workspace
├── .clang-format
├── .gitattributes
├── .gitignore
└── LICENSE
```

> `inc/menu_config_generated.h`、`src/menu_config_generated.c`、`src/parameter_config_generated.c` 由生成器生成，**不要手工修改**；应修改 `config/menu.json` 后重新生成。

## 菜单配置与生成器

### JSON 配置

`config/menu.json` 格式版本为 `1`，根节点包含 `id`、`title`、`items`。每个菜单项必须有全局唯一 `id`（`[a-z][a-z0-9_]*`）、`type` 和 `title`；所有标题（含 `root.title`）必须是可打印 ASCII，长度为 1–20 字符（第 21 列保留给选中箭头）。

| `type` | 含义 | 附加字段 |
| --- | --- | --- |
| `submenu` | 子菜单 | `items`（非空数组） |
| `numeric` | 数值参数 | `valueType`（`int16`/`int32`/`float32`）、`default`、可选 `min`/`max`、`target`（`host`/`local`）、可选 `persist`、`host` 需要唯一 `key`，`local` 需要白名单 `handler` |
| `text` | 只读文本 | 无 |
| `button` | 命令按钮 | `command`（可打印 ASCII，最长 61 字符） |
| `measurement` | 测量页入口 | 无；全配置必须且只能有一个 |

- `persist` 默认值：`host` 为 `false`，`local` 为 `true`。
- `host` 数值确认后通过 UART 发送 `<key> <value>`；`local` 数值确认后调用固件本地处理器，不向主控发送。
- 持久化参数在 EEPROM 中按 `id` 的 CRC32 映射为存储标签（自动检测冲突）。
- 允许的 `local` 处理器及范围：

| handler | 类型 | 范围 | 作用 |
| --- | --- | --- | --- |
| `oled_contrast` | `int16` | 0–255 | OLED 对比度 |
| `oled_oscfreq` | `int16` | 0–15 | OLED 振荡器频率（白名单中可用，默认菜单未使用） |
| `oled_inverse` | `int16` | 0–1 | 反显开关 |
| `oled_page8mask` | `int16` | 0–1 | 1 = 仅显示 7 行，释放第 8 页用于滚动补画 |
| `render_animation_factor` | `int16` | 2–16 | 菜单动画缓动因子 |
| `render_frame_interval` | `int16` | 1–50 | 渲染帧间隔（ms） |

配置校验失败时生成器不会写入任何生成文件。

### 使用生成器

```bash
# 重新生成配置 C/H 文件
python tools/generate_menu.py

# 只检查：JSON 合法且已提交的生成文件与当前 JSON 一致，否则返回非零
python tools/generate_menu.py --check

# 运行全部 Python 测试（生成器 + HTML 资源一致性）
python -m unittest discover -s tests -v
```

生成器仅依赖 Python 3 标准库（开发与测试使用 Python 3.10），输出为确定性的 ASCII + LF 文件，已提交到仓库，因此 Keil 固件构建不依赖 Python。

### 使用 HTML 配置器

直接在浏览器打开 `tools/menu_editor.html`（`file://` 即可，无需本地服务）：

1. 左侧编辑菜单树，可增删、修改字段、上移/下移项目；
2. 右侧实时显示 7×21 OLED 预览和校验错误；
3. 顶部 `Import JSON` 导入现有配置，`Export JSON` 仅在配置有效时可导出 `menu.json`；
4. 将导出的文件覆盖 `config/menu.json`，运行 `python tools/generate_menu.py` 更新固件配置。

HTML 配置器不直接读写工程文件，不启动服务，也不生成 C/H；其校验规则、默认配置和处理器列表与 Python 生成器保持同步（由测试检查）。

## 编译与烧录

### 环境

- Windows + VS Code，安装 **EIDE** 扩展（`cl.eide`，验证版本 3.27.2）
- **Keil C51** 工具链（验证版本 V9.60.7.0）
- 仅构建固件时不需要 Python；修改配置或运行测试时需要 Python 3.10+

### 构建

1. 用 VS Code 打开 `stc8g1k17a-serial-screen.code-workspace`；
2. 通过 EIDE 执行 `eide.project.build` / `eide.project.rebuild` / `eide.project.clean`（`.vscode/tasks.json` 中也提供了对应任务）；
3. 产物位于 `build/Debug/`（该目录不提交）：

- 固件：`build/Debug/stc8g1k17a-serial-screen.hex`
- 链接映射与内存报告：`build/Debug/stc8g1k17a-serial-screen.map`
- EIDE 日志：`build/Debug/unify_builder.log`

也可以由 EIDE 生成 `build/Debug/builder.params` 后，在 PowerShell 中直接调用 EIDE 后端构建：

```powershell
$builder = Get-ChildItem "$env:USERPROFILE\.vscode\extensions\cl.eide-*\res\tools\win32\unify_builder\unify_builder.exe" |
    Sort-Object LastWriteTime -Descending |
    Select-Object -First 1
& $builder.FullName -p "build\Debug\builder.params" --no-color
```

当前源码基线（Keil C51 V9.60.7.0，16 个 C 文件，0 warning / 0 error）：

```text
Program Size: data=132.1 xdata=506 const=1368 code=10546
```

> 该数字为本次清理后静态重新编译的结果；实际占用会随菜单配置和代码改动变化。

### 烧录

使用 [`stcgal`](https://github.com/grigorig/stcgal)（原项目验证版本 1.10）。`.eide/stc.flash.json` 中默认串口为 `COM6`，请按实际设备修改：

```powershell
stcgal -P stc8g -p COM6 -b 115200 -l 2400 -t 24000 -o program_eeprom_split=16384 build/Debug/stc8g1k17a-serial-screen.hex
```

- `-P stc8g`：STC8G 系列协议；`-p COM6`：USB-TTL 串口，按实际修改；
- `-t 24000`：24 MHz IRC 校准；固件内部再用 `CLKDIV` 分频到 6 MHz；
- `program_eeprom_split=16384`：程序空间与 EEPROM 在 0x4000 处分割，固件 IAP EEPROM 从 0x4000 开始；
- 开始握手后需要给目标板重新上电/复位；同一组 P3.0/P3.1 引脚同时用于 UART 通信与 ISP 下载。

## 串口协议速览

UART 参数为 **9600 baud, 8N1**，消息为可打印 ASCII（0x20–0x7E）行，接收端接受 `LF` 或 `CRLF`，发送统一使用 `CRLF`；单行最多 63 字节（不含行结束符），超长行整行丢弃至下一个 `LF`。完整说明与示例见 [docs/serial_screen_protocol.md](docs/serial_screen_protocol.md)。

| 主控 → 屏幕 | 行为 |
| --- | --- |
| `page menu` | 打开根菜单，取消本地正在编辑的数值 |
| `page measure` | 打开测量页；本地返回时回到根菜单 |
| `refresh <text>` | 清空测量内容并把文本写到第一行 |
| `append <text>` | 在测量内容末尾追加一行，超过 7 行滚出最旧行 |
| `reset` | 把全部 `host` 参数镜像恢复为 JSON 默认值（`persist: true` 的同时覆盖 EEPROM），不改本地屏幕设置 |

屏幕 → 主控：

- `host` 数值确认后发送 `<key> <value>`（整数无前导零；`float32` 为 8 位小数科学计数法，如 `gain +1.00000000e+00`）；
- 命令按钮确认后原样发送配置的 `command`；
- 所有消息以 `CRLF` 结束，屏幕不等待 ACK、不重试、不返回错误信息；无效/未知/错误参数命令不改变屏幕状态。

## 本地按键

| 场景 | Key 1（P5.4，`key_num=0`） | Key 2（P5.5，`key_num=1`） |
| --- | --- | --- |
| 菜单浏览 | 短按下一项，长按连发下一项 | 短按进入/确认，长按返回上一级 |
| 数值编辑 | 短按确认提交，长按移动编辑位 | 短按/连发递增当前位（`+`/`-` 切换符号，数字 0–9 循环） |
| 测量页 | — | 长按返回菜单（本地入口返回父菜单，`page measure` 打开则返回根菜单） |

## 测试

在仓库根目录运行：

```bash
# 验证默认配置合法且生成文件与 JSON 字节一致
python tools/generate_menu.py --check

# 生成器单元测试 + HTML 内嵌配置/处理器白名单一致性 + 仓库生成文件检查
python -m unittest discover -s tests -v
```

固件本身的编译使用 Keil C51 本地验证（参见上文构建步骤）；仓库不包含商业 Keil 工具链的自动化构建，也不包含硬件自动化测试，硬件相关行为需要在实验台上确认。

## 设计说明与已知边界

- **内存优先**：`data` 接近 8051 内部 RAM 上限，滑动动画缓冲区放在 `xdata`，字体与菜单/参数描述符放在 `code`；新增功能时优先复用现有缓冲区和 `bit` 状态。
- **EEPROM 文件系统**：`filesystem.c` 使用双 512 字节扇区日志式存储，记录格式为 `LABEL | SIZE | DATA`；空间不足时在扇区间 GC。掉电发生在追加新记录与标记旧记录失效之间时可能保留旧值，这是面向电赛的最小实现取舍。
- **无 ACK 协议**：按需求屏幕不确认、不重试、不回显错误；无效输入低成本丢弃。
- **配置约束**：只支持可打印 ASCII 文本；不支持中文/UTF-8 多字节字符；测量页固定 7 行 × 21 列。
- **验证范围**：本次清理仅做了静态编译、Python 单元测试与浏览器端配置器测试，未进行目标板烧录和硬件联调。

## 许可证

[MIT](LICENSE)
