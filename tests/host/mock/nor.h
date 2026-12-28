#ifndef TEST_NOR_H
#define TEST_NOR_H
#include <stdbool.h>
#include <stdint.h>

void Nor_Reset(void);
void Nor_PowerCycle(void);
extern uint8_t nor_bytes[0x400000];
extern uint8_t nor_settings[8192];
extern unsigned nor_programs, nor_erases, nor_headers, nor_fail_program;
extern unsigned nor_cut_program, nor_cut_erase, nor_cut_bytes, nor_verify_mismatch;
extern uint32_t nor_read_error_address;
extern bool nor_io_error;
extern bool nor_wel_fail, nor_busy_forever, nor_present;
#endif
