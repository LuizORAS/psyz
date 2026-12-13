#ifndef PSYZ_CLOCK_H
#define PSYZ_CLOCK_H

/**
 * @file clock.h
 * @brief The console's time: the host's clock, or counted in vertical blanks.
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Count the console's time in vertical blanks
 *
 * From the call on, the console's time stands still between two calls of
 * VSync and advances by one frame of the video mode at each vertical blank
 * VSync waits for. The root counters, the CD drive's sectors and the SPU's
 * samples come due then, on the thread that calls VSync. Nothing waits for
 * the host's clock, no thread of PsyZ runs the interrupts and no audio device
 * opens, so a program runs the same on every machine, as fast as the host
 * runs it. VSync(1) and the count VSync(0) returns are 0: no time passes
 * between two vertical blanks.
 *
 * Call it before the program starts the console's devices (ResetGraph,
 * SetRCnt, the SPU or the CD).
 */
void Psyz_ClockSetCounted(void);

/**
 * @brief Whether the console's time is counted in vertical blanks
 *
 * @return Non-zero once Psyz_ClockSetCounted was called
 */
int Psyz_ClockIsCounted(void);

/**
 * @brief The vertical blanks counted so far, which VSync(-1) returns
 *
 * @return The count since Psyz_ClockSetCounted
 */
unsigned int Psyz_ClockFrames(void);

#ifdef __cplusplus
}
#endif

#endif
