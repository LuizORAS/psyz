#ifndef PSYZ_CARD_H
#define PSYZ_CARD_H

/**
 * @file card.h
 * @brief The memory cards: host directories, or images of a whole card.
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Put the image of a whole memory card in a port
 *
 * The image is the card's 128 KiB as emulators keep them (.mcd): the "MC"
 * header frame, the 15 directory frames of the 15 blocks of 8 KiB, each
 * with its XOR checksum, then the blocks. From the call on, the BIOS's file
 * calls on the port's device (open, read, write, lseek, close, firstfile,
 * nextfile, erase, format) and the card's raw sectors (_card_read,
 * _card_write) work on the image's directory and blocks, laid out as a
 * card's, and each change is written to the file at once. A file that does not
 * exist is created as a formatted card. Without an image, the port's device is
 * a host directory (bu00, bu10).
 *
 * @param port 0 for the first port (bu00:), 1 for the second (bu10:)
 * @param path The image's file, or NULL to take the image out
 * @return 0, or -1 when the file cannot be read or created or is not 128 KiB
 */
int Psyz_CardSetImage(int port, const char* path);

#ifdef __cplusplus
}
#endif

#endif
