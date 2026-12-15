#include "stc8g.h"
#include "filesystem.h"

#define SECTOR_A 0x0000     // 扇区基地址
#define SECTOR_B 0x0200     // 偏移512字节
#define SECTOR_SIZE 512
#define DATA_OFFSET 1       // 首字节为活动标志

static int data_start = 0;  // 活动扇区起始位置
static int write_ptr = 0;   // 下一条写入位置

char file_buffer[4] = {0};

/*
 * 扇区首字节 0xAA 为活动标志
 * 单条数据格式：| LABEL | SIZE | DATA*n |
 * LABEL=0x00 表示已失效，0xFF 表示未写入
 */

// 搬运有效条目到对面扇区
void FS_GC(void)
{
    int old_base = data_start - DATA_OFFSET;
    int new_base = (old_base == SECTOR_A) ? SECTOR_B : SECTOR_A;
    int scan = data_start;
    int dst;
    unsigned char lbl, sz, i;

    EEPROM_Erase(new_base);
    dst = new_base + DATA_OFFSET;

    while (scan < write_ptr) {
        lbl = EEPROM_Read(scan);
        sz = EEPROM_Read(scan + 1);
        if (lbl != 0x00) {
            EEPROM_WriteByte(dst, lbl);
            EEPROM_WriteByte(dst + 1, sz);
            for (i = 0; i < sz; i++)
                EEPROM_WriteByte(dst + 2 + i, EEPROM_Read(scan + 2 + i));
            dst += 2 + sz;
        }
        scan += 2 + sz;
    }

    EEPROM_WriteByte(new_base, 0xAA);
    EEPROM_Erase(old_base);
    data_start = new_base + DATA_OFFSET;
    write_ptr = dst;
}

void FS_Init(void)
{
    int sector_base, scan;
    unsigned char lbl, sz;

    if (EEPROM_Read(SECTOR_A) == 0xAA) {
        sector_base = SECTOR_A;
    } else if (EEPROM_Read(SECTOR_B) == 0xAA) {
        sector_base = SECTOR_B;
    } else {
        EEPROM_Erase(SECTOR_A);
        EEPROM_WriteByte(SECTOR_A, 0xAA);
        data_start = write_ptr = SECTOR_A + DATA_OFFSET;
        return;
    }

    data_start = sector_base + DATA_OFFSET;
    scan = data_start;
    while (scan < sector_base + SECTOR_SIZE) {
        lbl = EEPROM_Read(scan);
        if (lbl == 0xFF) break;
        sz = EEPROM_Read(scan + 1);
        scan += 2 + sz;
    }
    write_ptr = scan;
}

void FS_WriteValue(unsigned char label, unsigned char size)
{
    int sector_end, old_write, scan;
    unsigned char lbl, sz;

    sector_end = (data_start - DATA_OFFSET) + SECTOR_SIZE;

    if (write_ptr + 2 + size > sector_end) {
        FS_GC();
        sector_end = (data_start - DATA_OFFSET) + SECTOR_SIZE;
        if (write_ptr + 2 + size > sector_end)
            return;
    }

    old_write = write_ptr;

    // 增加新条目
    EEPROM_WriteByte(write_ptr, label);
    EEPROM_WriteByte(write_ptr + 1, size);
    EEPROM_WriteArray(write_ptr + 2, file_buffer, size);
    write_ptr += 2 + size;

    // 标记失效
    scan = data_start;
    while (scan < old_write) {
        lbl = EEPROM_Read(scan);
        sz = EEPROM_Read(scan + 1);
        if (lbl == label)
            EEPROM_WriteByte(scan, 0x00);
        scan += 2 + sz;
    }
}

unsigned char FS_ReadValue(unsigned char label, unsigned char size)
{
    int scan = data_start;
    unsigned char lbl, sz, i, copy_size;

    for (i = 0; i < sizeof(file_buffer); i++)
        file_buffer[i] = 0;

    while (scan < write_ptr) {
        lbl = EEPROM_Read(scan);
        sz = EEPROM_Read(scan + 1);
        if (lbl == label) {
            copy_size = size;
            if (copy_size > sz) copy_size = sz;
            if (copy_size > sizeof(file_buffer)) copy_size = sizeof(file_buffer);
            for (i = 0; i < copy_size; i++)
                file_buffer[i] = EEPROM_Read(scan + 2 + i);
            return 1;
        }
        scan += 2 + sz;
    }

    return 0;
}
