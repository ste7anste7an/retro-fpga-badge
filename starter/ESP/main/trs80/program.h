#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
typedef enum {PROGRAM_OK,PROGRAM_FORMAT,PROGRAM_TRUNCATED,PROGRAM_RANGE,PROGRAM_CHECKSUM,PROGRAM_WRITE} program_result;
typedef int (*program_writer)(uint16_t address,const uint8_t *bytes,size_t size,void *context);
program_result program_read(FILE *f,bool cmd,program_writer writer,void *context,uint16_t *entry,size_t *total);
