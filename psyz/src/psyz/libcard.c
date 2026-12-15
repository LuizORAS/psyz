#include <psyz.h>
#include <libapi.h>
#include <psyz/log.h>
#include <kernel.h>
#include <romio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "../internal.h"

// 1:valid, 0:invalid
static inline int validate_chan(long chan) {
    unsigned int cardNo = (unsigned int)(chan & 15);
    unsigned int portNo = (unsigned int)(chan >> 4);
    if (cardNo >= 4) { // validate multi-tap card support
        return 0;
    }
    if (portNo >= 2) { // PS1 has only two memcard ports
        return 0;
    }
    return 1;
}

// The card images of Psyz_CardSetImage: a card is 16 blocks of 8 KiB, each
// 64 frames (sectors) of 128 bytes. Block 0 holds the "MC" header frame,
// then one directory frame for each of blocks 1 to 15, then the list of
// broken frames; the last byte of each of those frames is the XOR of the
// other 127.
#define CARD_FRAME 128
#define CARD_BLOCK 0x2000
#define CARD_BLOCKS 16
#define CARD_SIZE (CARD_BLOCK * CARD_BLOCKS)
#define CARD_NAME 21 // a file's name and its terminating zero
// A directory frame's state: a file's first, middle and last block, a free
// block, and a deleted file's blocks (0xA1 to 0xA3).
#define CARD_FIRST 0x51
#define CARD_MIDDLE 0x52
#define CARD_LAST 0x53
#define CARD_FREE 0xA0
#define CARD_UNUSED 0xA0 // the high nibble of a free or deleted block's state
#define CARD_NO_BLOCK 0xFFFF
// The descriptors of the image's open files, apart from the host's.
#define CARD_FD_BASE 0x4000
#define CARD_FILES 16

typedef struct {
    char* path;
    unsigned char data[CARD_SIZE];
} card_image_t;
static card_image_t* card_images[2];

typedef struct {
    card_image_t* image; // NULL when the descriptor is free
    int block;           // the file's first block
    unsigned int position;
} card_image_file_t;
static card_image_file_t card_image_files[CARD_FILES];

static struct {
    card_image_t* image;
    char pattern[CARD_NAME];
    int block; // the next block firstfile and nextfile look at
} card_image_search;

static unsigned char* card_dir(card_image_t* image, int block) {
    return image->data + block * CARD_FRAME;
}

static unsigned int card_u32(const unsigned char* p) {
    return p[0] | p[1] << 8 | p[2] << 16 | (unsigned int)p[3] << 24;
}

static void card_set_u32(unsigned char* p, unsigned int v) {
    p[0] = v, p[1] = v >> 8, p[2] = v >> 16, p[3] = v >> 24;
}

static int card_next(card_image_t* image, int block) {
    const unsigned char* dir = card_dir(image, block);
    int next = dir[8] | dir[9] << 8;
    return next == CARD_NO_BLOCK ? -1 : next + 1;
}

static void card_checksum(unsigned char* frame) {
    unsigned char x = 0;
    for (int i = 0; i < CARD_FRAME - 1; i++) {
        x ^= frame[i];
    }
    frame[CARD_FRAME - 1] = x;
}

static int card_formatted(card_image_t* image) {
    return image->data[0] == 'M' && image->data[1] == 'C';
}

static void card_save(card_image_t* image) {
    FILE* f = fopen(image->path, "wb");
    if (!f || fwrite(image->data, 1, CARD_SIZE, f) != CARD_SIZE) {
        ERRORF("failed to write the memory card image '%s'", image->path);
    }
    if (f) {
        fclose(f);
    }
}

// A formatted card, as PCSX-Redux makes one: the header, 15 free blocks, an
// empty list of broken frames and, in the block's last frame (63), a copy of
// the header.
static void card_format(card_image_t* image) {
    memset(image->data, 0, CARD_BLOCK);
    image->data[0] = 'M';
    image->data[1] = 'C';
    card_checksum(image->data);
    for (int i = 1; i < 36; i++) {
        unsigned char* frame = image->data + i * CARD_FRAME;
        if (i < CARD_BLOCKS) {
            frame[0] = CARD_FREE;
        } else {
            card_set_u32(frame, 0xFFFFFFFF);
        }
        frame[8] = frame[9] = 0xFF;
        card_checksum(frame);
    }
    memcpy(image->data + 63 * CARD_FRAME, image->data, CARD_FRAME);
}

int Psyz_CardSetImage(int port, const char* path) {
    card_image_t* image;
    FILE* f;
    if (port < 0 || port >= LEN(card_images)) {
        return -1;
    }
    if (card_images[port]) {
        free(card_images[port]->path);
        free(card_images[port]);
        card_images[port] = NULL;
    }
    if (!path) {
        return 0;
    }
    image = (card_image_t*)calloc(1, sizeof(card_image_t));
    image->path = strdup(path);
    f = fopen(path, "rb");
    if (f) {
        size_t size = fread(image->data, 1, CARD_SIZE, f);
        int more = fgetc(f) != EOF;
        fclose(f);
        if (size != CARD_SIZE || more) {
            ERRORF("the memory card image '%s' is not 128 KiB", path);
            free(image->path);
            free(image);
            return -1;
        }
    } else {
        card_format(image);
        card_save(image);
    }
    card_images[port] = image;
    return 0;
}

// The image of the device a path names ("bu00:NAME"), with *name the part
// after it; NULL when the path is not an image's.
static card_image_t* card_image_of(const char* path, const char** name) {
    if (path[0] != 'b' || path[1] != 'u' ||
        (path[2] != '0' && path[2] != '1') || path[3] != '0' ||
        path[4] != ':') {
        return NULL;
    }
    *name = path + 5;
    return card_images[path[2] - '0'];
}

static int card_find(card_image_t* image, const char* name) {
    for (int block = 1; block < CARD_BLOCKS; block++) {
        const unsigned char* dir = card_dir(image, block);
        if (dir[0] == CARD_FIRST &&
            strncmp((const char*)dir + 10, name, CARD_NAME - 1) == 0) {
            return block;
        }
    }
    return -1;
}

static card_image_file_t* card_image_file(int fd) {
    unsigned int index = (unsigned int)(fd - CARD_FD_BASE);
    if (index >= CARD_FILES || !card_image_files[index].image) {
        return NULL;
    }
    return &card_image_files[index];
}

// A file the BIOS creates takes the free blocks in order, as many as the
// upper half of the open's flag asks for.
static int card_create(card_image_t* image, const char* name, int blocks) {
    int chain[CARD_BLOCKS], count = 0;
    if (blocks < 1) {
        blocks = 1;
    }
    for (int block = 1; block < CARD_BLOCKS && count < blocks; block++) {
        if ((card_dir(image, block)[0] & 0xF0) == CARD_UNUSED) {
            chain[count++] = block;
        }
    }
    if (count < blocks) {
        return -1;
    }
    for (int i = 0; i < count; i++) {
        unsigned char* dir = card_dir(image, chain[i]);
        int next = i + 1 < count ? chain[i + 1] - 1 : CARD_NO_BLOCK;
        memset(dir, 0, CARD_FRAME);
        dir[0] = i == 0 ? CARD_FIRST : i + 1 < count ? CARD_MIDDLE : CARD_LAST;
        if (i == 0) {
            card_set_u32(dir + 4, (unsigned int)(count * CARD_BLOCK));
            strncpy((char*)dir + 10, name, CARD_NAME - 1);
        }
        dir[8] = next & 0xFF;
        dir[9] = next >> 8;
        card_checksum(dir);
    }
    return chain[0];
}

int card_image_open(const char* devname, int flag, int* result) {
    const char* name;
    card_image_t* image = card_image_of(devname, &name);
    int block, i;
    if (!image) {
        return 0;
    }
    *result = -1;
    if (!card_formatted(image)) {
        return 1;
    }
    for (i = 0; i < CARD_FILES && card_image_files[i].image; i++) {
    }
    if (i == CARD_FILES) {
        return 1;
    }
    if (flag & FCREAT) {
        // a second file of one name is refused (the game creates only a save
        // it did not find)
        if (card_find(image, name) >= 0) {
            return 1;
        }
        block = card_create(image, name, (int)((unsigned int)flag >> 16));
        if (block >= 0) {
            card_save(image);
        }
    } else {
        block = card_find(image, name);
    }
    if (block < 0) {
        return 1;
    }
    card_image_files[i].image = image;
    card_image_files[i].block = block;
    card_image_files[i].position = 0;
    *result = CARD_FD_BASE + i;
    return 1;
}

int card_image_close(int fd, int* result) {
    card_image_file_t* file = card_image_file(fd);
    if (!file) {
        return 0;
    }
    file->image = NULL;
    *result = fd; // the BIOS's close returns the descriptor
    return 1;
}

int card_image_lseek(int fd, unsigned int offset, int flag, long* result) {
    card_image_file_t* file = card_image_file(fd);
    if (!file) {
        return 0;
    }
    if (flag == SEEK_SET) {
        file->position = offset;
    } else if (flag == SEEK_CUR) {
        file->position += offset;
    } else {
        *result = -1;
        return 1;
    }
    *result = (long)file->position;
    return 1;
}

// Copies between the file's blocks, from its position on, and buf; returns
// the bytes copied, which stop at the file's end.
static long card_transfer(
    card_image_file_t* file, void* buf, long n, int write) {
    card_image_t* image = file->image;
    unsigned int size = card_u32(card_dir(image, file->block) + 4);
    long done = 0;
    while (done < n && file->position < size) {
        int block = file->block;
        unsigned int at = file->position % CARD_BLOCK;
        unsigned int part = CARD_BLOCK - at;
        for (unsigned int i = file->position / CARD_BLOCK; i && block > 0;
             i--) {
            block = card_next(image, block);
        }
        if (block <= 0) {
            break;
        }
        if (part > (unsigned int)(n - done)) {
            part = (unsigned int)(n - done);
        }
        if (part > size - file->position) {
            part = size - file->position;
        }
        if (write) {
            memcpy(
                image->data + block * CARD_BLOCK + at, (char*)buf + done, part);
        } else {
            memcpy(
                (char*)buf + done, image->data + block * CARD_BLOCK + at, part);
        }
        done += part;
        file->position += part;
    }
    return done;
}

int card_image_read(int fd, void* buf, long n, long* result) {
    card_image_file_t* file = card_image_file(fd);
    if (!file) {
        return 0;
    }
    *result = card_transfer(file, buf, n, 0);
    raise_card_io_end(fd);
    return 1;
}

int card_image_write(int fd, const void* buf, long n, long* result) {
    card_image_file_t* file = card_image_file(fd);
    if (!file) {
        return 0;
    }
    *result = card_transfer(file, (void*)buf, n, 1);
    card_save(file->image);
    raise_card_io_end(fd);
    return 1;
}

// The BIOS's names: '?' stands for any one character, '*' for the rest.
static int card_match(const char* pattern, const char* name) {
    if (!*pattern) {
        return 1; // the device alone, as PsyZ's host directories take it
    }
    for (;; pattern++, name++) {
        if (*pattern == '*') {
            return 1;
        }
        if (!*pattern || !*name) {
            return *pattern == *name;
        }
        if (*pattern != '?' && *pattern != *name) {
            return 0;
        }
    }
}

static struct DIRENTRY* card_search(struct DIRENTRY* entry) {
    card_image_t* image = card_image_search.image;
    if (!image || !card_formatted(image)) {
        return NULL;
    }
    while (card_image_search.block < CARD_BLOCKS) {
        int block = card_image_search.block++;
        const unsigned char* dir = card_dir(image, block);
        char name[CARD_NAME];
        if (dir[0] != CARD_FIRST) {
            continue;
        }
        memcpy(name, dir + 10, CARD_NAME - 1);
        name[CARD_NAME - 1] = '\0';
        if (!card_match(card_image_search.pattern, name)) {
            continue;
        }
        strncpy(entry->name, name, sizeof(entry->name) - 1);
        entry->name[sizeof(entry->name) - 1] = '\0';
        entry->attr = CARD_FIRST & 0xF0;
        entry->size = (int)card_u32(dir + 4);
        entry->next = NULL;
        memset(entry->system, 0, sizeof(entry->system));
        return entry;
    }
    return NULL;
}

int card_image_firstfile(
    const char* path, struct DIRENTRY* entry, struct DIRENTRY** result) {
    const char* name;
    card_image_t* image = card_image_of(path, &name);
    if (!image) {
        card_image_search.image = NULL;
        return 0;
    }
    card_image_search.image = image;
    strncpy(card_image_search.pattern, name, CARD_NAME - 1);
    card_image_search.pattern[CARD_NAME - 1] = '\0';
    card_image_search.block = 1;
    *result = card_search(entry);
    return 1;
}

int card_image_nextfile(struct DIRENTRY* entry, struct DIRENTRY** result) {
    if (!card_image_search.image) {
        return 0;
    }
    *result = entry ? card_search(entry) : NULL;
    return 1;
}

int card_image_erase(const char* path, long* result) {
    const char* name;
    card_image_t* image = card_image_of(path, &name);
    int block;
    if (!image) {
        return 0;
    }
    block = card_formatted(image) ? card_find(image, name) : -1;
    *result = block >= 0;
    while (block > 0) {
        unsigned char* dir = card_dir(image, block);
        int next = card_next(image, block);
        dir[0] = (unsigned char)((dir[0] & 0x0F) | CARD_UNUSED);
        card_checksum(dir);
        block = next;
    }
    if (*result) {
        card_save(image);
    }
    return 1;
}

int card_image_format(const char* path, long* result) {
    const char* name;
    card_image_t* image = card_image_of(path, &name);
    if (!image) {
        return 0;
    }
    card_format(image);
    card_save(image);
    *result = 1;
    return 1;
}

// The image of a channel's card, for the raw frames and the events.
static card_image_t* card_image_of_chan(long chan) {
    if (chan < 0 || (chan & 15) || (chan >> 4) >= LEN(card_images)) {
        return NULL;
    }
    return card_images[chan >> 4];
}

void _bu_init(void) {
#ifdef _MSC_VER
    NOT_IMPLEMENTED;
#elif __MINGW32__
    if (!card_images[0]) {
        mkdir("bu00");
    }
    if (!card_images[1]) {
        mkdir("bu10");
    }
#else
    if (!card_images[0]) {
        mkdir("bu00", 0755);
    }
    if (!card_images[1]) {
        mkdir("bu10", 0755);
    }
#endif
}

long _card_auto(long val) {
    NOT_IMPLEMENTED;
    return val;
}

static long last_chan;

// Cards live as host directories or images and are always plugged in, but
// there is no multi-tap, so its extra slots time out like an empty port. An
// image without the header is a new card, as the BIOS finds an unformatted
// one when it loads the directory.
static long card_op(unsigned int sw_desc, long chan, int load) {
    if (!validate_chan(chan)) {
        return 0;
    }
    last_chan = chan;
    card_image_t* image = card_image_of_chan(chan);
    unsigned int spec = (chan & 15)                               ? EvSpTIMOUT
                        : load && image && !card_formatted(image) ? EvSpNEW
                                                                  : EvSpIOE;
    if (sw_desc) {
        Psyz_KernelRaise(sw_desc, spec);
    }
    Psyz_KernelRaise(HwCARD, spec);
    return 1;
}

// the BIOS has 16 file slots, so no more than 16 FASYNC memory card files
static int card_async_fds[16];
static int card_async_len;

int open_card_fd(int fd, const char* devname, int flag) {
    if (fd < 0 || !(flag & FASYNC)) {
        return fd;
    }
    if (devname[0] != 'b' || devname[1] != 'u') {
        DEBUGF("FASYNC ignored for %s", devname);
        return fd;
    }
    if (card_async_len >= LEN(card_async_fds)) {
        WARNF(
            "too many FASYNC file descriptors, %s stays synchronous", devname);
        return fd;
    }
    card_async_fds[card_async_len++] = fd;
    return fd;
}

void close_card_fd(int fd) {
    for (int i = 0; i < card_async_len; i++) {
        if (card_async_fds[i] == fd) {
            card_async_fds[i] = card_async_fds[--card_async_len];
            return;
        }
    }
}

void raise_card_io_end(int fd) {
    for (int i = 0; i < card_async_len; i++) {
        if (card_async_fds[i] == fd) {
            Psyz_KernelRaise(SwCARD, EvSpIOE);
            return;
        }
    }
}

long _card_info(long chan) { return card_op(SwCARD, chan, 0); }

long _card_load(long chan) { return card_op(SwCARD, chan, 1); }

void _new_card(void) {}

long _card_status(long drv) {
    (void)drv;
    return 1;
}

long _card_wait(long drv) {
    (void)drv;
    return 1;
}

unsigned long _card_chan(void) { return (unsigned long)last_chan; }

void InitCARD2(long val) { (void)val; }

long StartCARD2(void) { return 1; }

long StopCARD2(void) { return 1; }

void _ExitCard(void) {}

static void _bzero(unsigned char* p, int n) { memset(p, 0, n); }

long _card_sector_write(long chan, long block, unsigned char* buf) {
    unsigned char sp10[0x80];
    u8 checksum;
    s32 retries;
    s32 i;
    u8* var_v1;
    u8* var_v1_2;

    retries = 0;
    var_v1 = buf;
    checksum = 0;
    for (i = 0; i < 0x7F; i++) {
        checksum ^= *var_v1++;
    }
    *var_v1 = checksum;
    while (1) {
        if (retries < 8) {
            _new_card();
            if (_card_write(chan, block, buf) == 1) {
                do {
                } while (!(_card_status(chan >> 4) & 1));
                var_v1_2 = sp10;
                _bzero(var_v1_2, sizeof(sp10));
                _new_card();
                if (_card_read(chan, block, var_v1_2) != 1) {
                    ERRORF("card read error\n");
                } else {
                    do {
                    } while (!(_card_status(chan >> 4) & 1));
                }
                var_v1 = sp10;
                checksum = 0;
                for (i = 0; i < 0x7F; i++) {
                    checksum ^= *var_v1++;
                }
                if (buf[0x7F] == checksum) {
                    return 1;
                }
                retries++;
            } else {
                return 0;
            }
        } else {
            break;
        }
    }
    return 0;
}

// A raw frame (sector) of the card: an image's, or only the completion event
// on a host directory.
long _card_write(long chan, long block, unsigned char* buf) {
    card_image_t* image = card_image_of_chan(chan);
    if (image && (unsigned long)block < CARD_SIZE / CARD_FRAME) {
        memcpy(image->data + block * CARD_FRAME, buf, CARD_FRAME);
        card_save(image);
    } else if (!image) {
        LOG_ONCE("raw sectors are not emulated, only the completion event");
    }
    return card_op(0, chan, 0);
}

long _card_read(long chan, long block, unsigned char* buf) {
    card_image_t* image = card_image_of_chan(chan);
    if (image && (unsigned long)block < CARD_SIZE / CARD_FRAME) {
        memcpy(buf, image->data + block * CARD_FRAME, CARD_FRAME);
    } else if (!image) {
        LOG_ONCE("raw sectors are not emulated, only the completion event");
    }
    return card_op(0, chan, 0);
}
