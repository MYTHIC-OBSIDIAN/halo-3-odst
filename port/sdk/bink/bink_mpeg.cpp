// port/sdk/bink (both hosts): the startup movie at the head of the opening movie (interface: bink_mpeg.h).
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// the game's SDK has no <stdint.h>
typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef int int32_t;
typedef unsigned int uint32_t;
typedef long long int64_t;
typedef unsigned long long uint64_t;
#define PLM_HAVE_STDINT_TYPES
#define PLM_NO_STDIO
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"

#include "bink_mpeg.h"

namespace {

const unsigned k_block = PLM_AUDIO_SAMPLES_PER_FRAME;

} // namespace

struct bink_mpeg {
    void *data;
    unsigned size;
    unsigned rate, rate_divisor; // the intro's frame rate
    unsigned frames;
    plm_t *video;                // the video stream only
    plm_t *audio;                // the sound only
    plm_frame_t *frame;          // the picture shown (0 before the first decode)
    double frame_step;           // the movie's own frame time, seconds
    int video_ended;
    // sound: the decoded source samples (two blocks, stereo), from source sample buffer_start
    unsigned source_rate, out_rate;
    float buffer[2 * k_block * 2];
    unsigned long long buffer_start;
    unsigned buffer_count;
    int audio_ended;
    unsigned long long out_sample; // the next output sample
};

extern "C" struct bink_mpeg *bink_mpeg_open(void *data, unsigned size, unsigned rate, unsigned rate_divisor)
{
    if (data == 0 || size < 16 || rate == 0 || rate_divisor == 0) {
        free(data);
        return 0;
    }
    bink_mpeg *m = (bink_mpeg *)malloc(sizeof(bink_mpeg));
    if (m == 0) {
        free(data);
        return 0;
    }
    memset(m, 0, sizeof(*m));
    m->data = data;
    m->size = size;
    m->rate = rate;
    m->rate_divisor = rate_divisor;
    m->video = plm_create_with_memory((uint8_t *)data, size, 0);
    m->audio = plm_create_with_memory((uint8_t *)data, size, 0);
    if (m->video == 0 || m->audio == 0 || !plm_has_headers(m->video) || plm_get_num_video_streams(m->video) < 1) {
        bink_mpeg_close(m);
        return 0;
    }
    plm_set_audio_enabled(m->video, 0);
    plm_set_video_enabled(m->audio, 0);
    plm_set_loop(m->video, 0);
    plm_set_loop(m->audio, 0);
    const double fps = plm_get_framerate(m->video);
    m->frame_step = fps > 0.0 ? 1.0 / fps : 1.0 / 30.0;
    const double seconds = plm_get_duration(m->video);
    plm_rewind(m->video);
    const double count = seconds * (double)rate / (double)rate_divisor;
    m->frames = count > 0.0 ? (unsigned)(count + 0.5) : 0;
    if (m->frames == 0) {
        bink_mpeg_close(m);
        return 0;
    }
    m->source_rate = plm_get_num_audio_streams(m->audio) > 0 ? (unsigned)plm_get_samplerate(m->audio) : 0;
    if (m->source_rate == 0)
        m->audio_ended = 1;
    return m;
}

extern "C" void bink_mpeg_close(struct bink_mpeg *m)
{
    if (m == 0)
        return;
    if (m->video)
        plm_destroy(m->video);
    if (m->audio)
        plm_destroy(m->audio);
    free(m->data);
    free(m);
}

extern "C" unsigned bink_mpeg_frame_count(const struct bink_mpeg *m) { return m ? m->frames : 0; }

extern "C" unsigned long long bink_mpeg_frame_sample(const struct bink_mpeg *m, unsigned frame, unsigned sample_rate)
{
    return (unsigned long long)frame * sample_rate * m->rate_divisor / m->rate;
}

namespace {

// One plane, scaled to fit (nearest sample) into the rectangle at (x0, y0) of w x h; the rest of the plane `fill`.
void scale_plane(const plm_plane_t &source, unsigned source_width, unsigned source_height, unsigned char *out,
    unsigned pitch, unsigned out_width, unsigned out_height, unsigned x0, unsigned y0, unsigned w, unsigned h,
    unsigned char fill)
{
    for (unsigned y = 0; y < out_height; y++) {
        unsigned char *row = out + (size_t)y * pitch;
        if (y < y0 || y >= y0 + h || w == 0) {
            memset(row, fill, out_width);
            continue;
        }
        const unsigned sy = (unsigned)((unsigned long long)(y - y0) * source_height / h);
        const unsigned char *in = source.data + (size_t)(sy < source.height ? sy : source.height - 1) * source.width;
        if (x0)
            memset(row, fill, x0);
        for (unsigned x = 0; x < w; x++) {
            const unsigned sx = (unsigned)((unsigned long long)x * source_width / w);
            row[x0 + x] = in[sx < source.width ? sx : source.width - 1];
        }
        if (x0 + w < out_width)
            memset(row + x0 + w, fill, out_width - x0 - w);
    }
}

} // namespace

extern "C" void bink_mpeg_video(struct bink_mpeg *m, unsigned frame, const bink_video_planes *out, unsigned width,
    unsigned height)
{
    const double target = (double)frame * m->rate_divisor / m->rate;
    if (m->frame == 0 || target + m->frame_step * 0.5 < m->frame->time) {
        // the first frame, or back before the picture shown (a seek): from the start
        plm_rewind(m->video);
        m->video_ended = 0;
        m->frame = plm_decode_video(m->video);
        if (m->frame == 0) {
            m->video_ended = 1;
            return;
        }
    }
    // on to the movie's frame showing at `target` (the last one past its end)
    while (!m->video_ended && m->frame->time + m->frame_step * 0.5 <= target) {
        plm_frame_t *next = plm_decode_video(m->video);
        if (next == 0) {
            m->video_ended = 1;
            break;
        }
        m->frame = next;
    }
    const plm_frame_t *f = m->frame;
    if (f->width == 0 || f->height == 0)
        return;
    // fit, keeping the movie's shape, centred (chroma at half size, on even luma positions)
    unsigned w = width, h = (unsigned)((unsigned long long)width * f->height / f->width);
    if (h > height) {
        h = height;
        w = (unsigned)((unsigned long long)height * f->width / f->height);
    }
    w &= ~1u;
    h &= ~1u;
    const unsigned x0 = ((width - w) / 2) & ~1u, y0 = ((height - h) / 2) & ~1u;
    const unsigned chroma_width = (width + 1) / 2, chroma_height = (height + 1) / 2;
    scale_plane(f->y, f->width, f->height, out->data[0], out->pitch[0], width, height, x0, y0, w, h, 16);
    scale_plane(f->cb, (f->width + 1) / 2, (f->height + 1) / 2, out->data[1], out->pitch[1], chroma_width,
        chroma_height, x0 / 2, y0 / 2, w / 2, h / 2, 128);
    scale_plane(f->cr, (f->width + 1) / 2, (f->height + 1) / 2, out->data[2], out->pitch[2], chroma_width,
        chroma_height, x0 / 2, y0 / 2, w / 2, h / 2, 128);
    if (out->data[3])
        for (unsigned y = 0; y < height; y++)
            memset(out->data[3] + (size_t)y * out->pitch[3], 255, width);
}

extern "C" void bink_mpeg_audio_seek(struct bink_mpeg *m, unsigned long long sample, unsigned sample_rate)
{
    m->out_rate = sample_rate;
    m->out_sample = sample;
    m->buffer_start = 0;
    m->buffer_count = 0;
    if (m->source_rate == 0)
        return;
    plm_rewind(m->audio);
    m->audio_ended = 0;
}

namespace {

// Source sample `index` (stereo): decodes on as needed, keeping the last two blocks. Silence past the sound.
void source_sample(bink_mpeg *m, unsigned long long index, float *left, float *right)
{
    while (!m->audio_ended && index >= m->buffer_start + m->buffer_count) {
        plm_samples_t *samples = plm_decode_audio(m->audio);
        if (samples == 0) {
            m->audio_ended = 1;
            break;
        }
        if (m->buffer_count == 2 * k_block) {
            memmove(m->buffer, m->buffer + 2 * k_block, sizeof(float) * 2 * k_block);
            m->buffer_start += k_block;
            m->buffer_count = k_block;
        }
        memcpy(m->buffer + 2 * m->buffer_count, samples->interleaved, sizeof(float) * 2 * k_block);
        m->buffer_count += k_block;
    }
    if (index < m->buffer_start || index >= m->buffer_start + m->buffer_count) {
        *left = *right = 0.0f;
        return;
    }
    const float *s = m->buffer + 2 * (index - m->buffer_start);
    *left = s[0];
    *right = s[1];
}

} // namespace

extern "C" void bink_mpeg_audio(struct bink_mpeg *m, float *out, unsigned frames, unsigned channels)
{
    for (unsigned n = 0; n < frames; n++) {
        float l = 0.0f, r = 0.0f;
        if (m->source_rate && m->out_rate) {
            // linear between the two source samples around this output sample's time
            const unsigned long long scaled = (m->out_sample + n) * (unsigned long long)m->source_rate;
            const unsigned long long index = scaled / m->out_rate;
            const float t = (float)(scaled % m->out_rate) / (float)m->out_rate;
            float l0, r0, l1, r1;
            source_sample(m, index, &l0, &r0);
            source_sample(m, index + 1, &l1, &r1);
            l = l0 + (l1 - l0) * t;
            r = r0 + (r1 - r0) * t;
        }
        float *slot = out + (size_t)n * channels;
        if (channels == 1) {
            slot[0] = 0.5f * (l + r);
        } else {
            slot[0] = l;
            slot[1] = r;
            for (unsigned c = 2; c < channels; c++)
                slot[c] = 0.0f;
        }
    }
    m->out_sample += frames;
}
