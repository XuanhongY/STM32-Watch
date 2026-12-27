#ifndef TEST_NOR_H
#define TEST_NOR_H
#include <stdbool.h>
#include <stdint.h>

void Nor_Reset(void);
extern uint8_t nor_bytes[0x400000];
extern unsigned nor_programs, nor_erases, nor_headers, nor_fail_program;
extern bool nor_wel_fail, nor_busy_forever, nor_present;
#endif
