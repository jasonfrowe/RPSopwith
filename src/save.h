#ifndef SAVE_H
#define SAVE_H

#include <stdbool.h>
#include <stdint.h>

#define SCORES 5
typedef struct
{
    uint16_t magic;
    uint8_t old, arcade, music;
    int32_t score[SCORES];
    char name[SCORES][4];
    uint8_t sum;
} save_t;
extern save_t saved;

void save_load(void);
void save_store(void);

#endif
