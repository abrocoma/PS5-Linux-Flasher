#pragma once
#include <stddef.h>
/* Download the m2linux starter to /data/ps5-linux. 0 = OK; msg filled either way. */
int m2_setup(char *msg, size_t ml);
/* Write /data/ps5-linux/vram.txt = mb MB (hex bytes). 0 = OK. */
int m2_setvram(int mb, char *msg, size_t ml);
/* Download the newest m2loader.elf into itsPLK's Payload Manager. 0 = OK. */
int m2_getloader(const char *name, char *msg, size_t ml);
