#ifndef TPG_H
#define TPG_H

#include <stdint.h>
#include <stdbool.h>

#define N_SAMPLES    24
#define N_PED        4
#define MAX_HITS     4
#define THRESHOLD    50
#define N_TAPS       3
#define FRAC_BITS    8       /* weights are scaled by 2^8 = 256 */
#define FILTER_DELAY 1       /* the filter delays the signal by 1 sample */
#define PEAK_DELAY   1       /* the peak finder needs 1 more sample */
#define LATENCY      (FILTER_DELAY + PEAK_DELAY)
#define ENERGY_MAX   0xFFF   /* 4095: largest value in 12 bits */
#define SAT_BIT      28      /* flag: energy was saturated */
#define CHANNEL_ID   5
#define N_BC         3564    /* bunch crossings per LHC orbit (BCID 0..3563) */

/* FIR weights in fixed point (defined in tpg.c) */
extern const int16_t weights_fx[N_TAPS];

typedef struct {
    int     bcid;     /* when: sample number */
    int16_t energy;   /* how much: pulse height */
} hit_t;

uint16_t compute_pedestal(const uint16_t samples[N_SAMPLES]);
void     subtract_pedestal(const uint16_t in[N_SAMPLES], int16_t out[N_SAMPLES], uint16_t pedestal);
void     filter_fixed(const int16_t in[N_SAMPLES], int16_t out[N_SAMPLES]);
int      find_hits(const int16_t data[N_SAMPLES], int16_t threshold, int delay, hit_t hits[MAX_HITS]);

uint32_t pack_hit(hit_t h, uint8_t channel);
uint16_t get_energy(uint32_t word);
uint16_t get_bcid(uint32_t word);
uint8_t  get_channel(uint32_t word);
uint8_t  get_saturated(uint32_t word);

typedef struct {
    bool      valid;   /* 1 if a hit was found in this step */
    uint32_t word;    /* packed hit (only when valid == 1) */
} tpg_out_t;

tpg_out_t tpg_step(uint16_t adc, uint16_t pedestal, bool reset);

/* HLS top function: one call = one clock. Outputs through pointers. */
void tpg_top(uint16_t adc, uint16_t pedestal, bool reset, bool *valid, uint32_t *word);

#endif