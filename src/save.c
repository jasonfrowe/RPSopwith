/* The high scores and the options, in SAVE:sopwith.dat. */
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "save.h"

#define MAGIC 0x5331 /* "1S" */
static const char path[] = "SAVE:sopwith.dat", new_path[] = "SAVE:sopwith.new";

save_t saved;

static uint8_t sum(void)
{
    const uint8_t *p = (const uint8_t *)&saved;
    uint8_t s = 0x5A;
    for (uint8_t i = 0; i < offsetof(save_t, sum); i++)
        s = (uint8_t)((s << 1 | s >> 7) + p[i]);
    return s;
}

void save_load(void)
{
    int fd = open(path, O_RDONLY);
    if (fd >= 0) {
        read(fd, &saved, sizeof(saved));
        close(fd);
    }
    if (saved.magic == MAGIC && saved.sum == sum())
        return;
    static const char names[SCORES][4] = {"DLC", "ACE", "SNO", "BAR", "OXO"};
    memset(&saved, 0, sizeof(saved));
    saved.magic = MAGIC;
    saved.music = true;
    for (uint8_t i = 0; i < SCORES; i++) {
        saved.score[i] = (int32_t)(SCORES - i) * 500;
        memcpy(saved.name[i], names[i], 4);
    }
}

/* As the RP6502 docs advise: write a new file, then rename it over the old. */
void save_store(void)
{
    saved.sum = sum();
    int fd = open(new_path, O_WRONLY | O_CREAT | O_TRUNC);
    if (fd < 0)
        return;
    bool ok = write(fd, &saved, sizeof(saved)) == (int)sizeof(saved) && syncfs(fd) == 0;
    if (close(fd) == 0 && ok)
        rename(new_path, path);
}
