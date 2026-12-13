// port/sdk/bink (both hosts): the startup movie (the console's own startup animation, bin\media\startup.mpg, which
// the game reads as d:\bink\startup.mpg: port/sdk/kernel/storage.c) played at the head of the game's opening movie
// (bink\intro_60.bik), as the console showed it before the game's own intro. bink_read.cpp opens it with the intro
// and plays it as the intro's first frames; this decodes it (MPEG-1 video and MP2 audio: pl_mpeg.h, MIT) into the
// intro's planes and sound tracks, at the intro's size, frame rate and sample rate. Built like the game (its file
// calls and allocator).
#ifndef PORT_BINK_MPEG_H
#define PORT_BINK_MPEG_H

#include "bink_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

struct bink_mpeg;

// Opens the movie in `data` (`size` bytes, from malloc: freed by bink_mpeg_close, or now if it is not a movie). Its
// frames are counted at `rate` / `rate_divisor` frames per second (the intro's). 0 if it has no video.
struct bink_mpeg *bink_mpeg_open(void *data, unsigned size, unsigned rate, unsigned rate_divisor);
void bink_mpeg_close(struct bink_mpeg *movie);
// Its frames at the intro's frame rate.
unsigned bink_mpeg_frame_count(const struct bink_mpeg *movie);
// Frame `frame` (0-based, at the intro's rate) into `out`: Y, Cb, Cr planes of a `width` x `height` picture (the
// movie scaled to fit, centred, the rest black), alpha (if any) opaque.
void bink_mpeg_video(struct bink_mpeg *movie, unsigned frame, const bink_video_planes *out, unsigned width,
    unsigned height);
// The sound from sample `sample` on (at `sample_rate`): the next bink_mpeg_audio calls continue from there.
void bink_mpeg_audio_seek(struct bink_mpeg *movie, unsigned long long sample, unsigned sample_rate);
// The next `frames` samples at the seek's rate, `channels` interleaved (stereo, mono mixed down, other channels
// silent), full scale +-1; silence past the movie's sound.
void bink_mpeg_audio(struct bink_mpeg *movie, float *out, unsigned frames, unsigned channels);
// The first sample of frame `frame` (0-based) at `sample_rate`, at the intro's frame rate.
unsigned long long bink_mpeg_frame_sample(const struct bink_mpeg *movie, unsigned frame, unsigned sample_rate);

#ifdef __cplusplus
}
#endif

#endif
