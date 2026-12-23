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
 * @brief Run the console's time from a recording of the console
 *
 * The counted clock (Psyz_ClockSetCounted), except that nothing comes due by
 * itself: no root counter's interrupt, no sector of the drive's read and no
 * end of the MDEC output's transfer, which is held until the program ends
 * it. The program delivers each where its recording placed it,
 * with Psyz_ClockFireVBlank, Psyz_ClockFireCounter, Psyz_ClockFireDrive and
 * Psyz_ClockFireMdecOut, says whether that channel shows busy meanwhile
 * (Psyz_ClockShowMdecOutBusy), and gives what VSync returns.
 *
 * Call it before the program starts the console's devices.
 */
void Psyz_ClockSetReplay(void);

/**
 * @brief Whether the console's time runs from a recording
 *
 * @return Non-zero once Psyz_ClockSetReplay was called
 */
int Psyz_ClockIsReplay(void);

/**
 * @brief One vertical blank: the frame's time and SPU samples, then its
 * interrupt, as VSync's wait gives it on the counted clock
 */
void Psyz_ClockFireVBlank(void);

/**
 * @brief The interrupt of a root counter, 0 to 2, as when it comes due
 *
 * @return Non-zero when the counter raises interrupts (SetRCnt with
 * RCntMdINTR)
 */
int Psyz_ClockFireCounter(int counter);

/**
 * @brief The next sector of the drive's read (CdlReadN, CdlReadS), as when
 * it comes due
 *
 * @return Non-zero when the drive reads
 */
int Psyz_ClockFireDrive(void);

/**
 * @brief The end of the MDEC output's transfer, held since its words came
 *
 * @return Non-zero when a transfer was held
 */
int Psyz_ClockFireMdecOut(void);

/**
 * @brief Whether a held MDEC output's transfer shows its channel busy
 *
 * A console's channel can show its transfer done before the transfer's
 * interrupt comes; the recording says which the program read.
 *
 * @return Non-zero when a transfer is held, whose channel then shows busy as
 * asked
 */
int Psyz_ClockShowMdecOutBusy(int busy);

/**
 * @brief The console's time while the program spins until an interrupt comes
 *
 * A console's time runs while its code spins on a state an interrupt
 * changes; the counted clock's runs only in VSync. On the counted clock this
 * runs it to the next interrupt: a root counter's or a device's (a sector of
 * the drive's read) when it comes due before the next vertical blank, else
 * that blank, as VSync(0) gives it (the callback of Psyz_SetVSyncCb, the
 * pads, the frame's time and SPU samples, then its interrupt). On the replay
 * clock nothing comes due by itself, and on the host's clock the timers that
 * came due run.
 */
void Psyz_ClockSpin(void);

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
