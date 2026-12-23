#include "tpg.h"

const int16_t weights_fx[N_TAPS] = {64, 128, 64};

/* Pedestal = average of the first N_PED samples (before the pulse) */
uint16_t compute_pedestal(const uint16_t samples[N_SAMPLES])
{
    uint32_t sum = 0;          /* 32 bits: a sum can need more bits */
    for (int i = 0; i < N_PED; i++) {
        sum += samples[i];
    }
    return sum / N_PED;
}

void subtract_pedestal(const uint16_t in[N_SAMPLES], int16_t out[N_SAMPLES], uint16_t pedestal)
{
    for (int i = 0; i < N_SAMPLES; i++)
    {
        out[i] = in[i] - pedestal;
    }
}

int find_hits(const int16_t data[N_SAMPLES], int16_t threshold, int delay, hit_t hits[MAX_HITS])
{
    int count = 0;
    for (int i = 1; i < N_SAMPLES-1; i++)
    {
        if (count < MAX_HITS && data[i] > threshold && data[i] > data[i-1] && data[i] >= data[i+1])
        {
            hits[count].bcid = i-delay;
            hits[count++].energy = data[i];
        }
    }
    return count;
}

void filter_fixed(const int16_t in[N_SAMPLES], int16_t out[N_SAMPLES])
{
    int32_t sum=0;  /* 32 bits: a sum can need more bits */
    for(int i=0; i<N_SAMPLES; i++)
    {
        sum = 0;
        for(int k=0; k<N_TAPS; k++)
        {
            if (i-k >= 0)
            {
                sum += weights_fx[k] * in[i-k];
            }
        }
        out[i] = (sum + (1 << (FRAC_BITS - 1))) >> FRAC_BITS;
    }
}

uint32_t pack_hit(hit_t h, uint8_t channel)
{
    int16_t energy = h.energy;
    uint32_t word = 0;

    if (energy > ENERGY_MAX)
    {
        energy = ENERGY_MAX;
        word |= 1u << SAT_BIT;
    }
    else if (energy < 0)
    {
        energy = 0;
    }
    word |=  (uint32_t)energy & 0xFFF;           /* bits 11..0  */
    word |= ((uint32_t)h.bcid   & 0xFFF) << 12;    /* bits 23..12 */
    word |= ((uint32_t)channel  & 0xF)   << 24;    /* bits 27..24 */

    return word;
}

uint16_t get_energy(uint32_t word)
{
    word &= 0xFFF;  /* bits 11..0 */
    return (uint16_t)word;
}

uint16_t get_bcid(uint32_t word)
{
    word >>= 12;    /* bits 23..12 */
    word &= 0xFFF;
    return (uint16_t)word;
}

uint8_t  get_channel(uint32_t word)
{
    word >>= 24;    /* bits 27..24 */
    word &= 0xF;
    return (uint8_t)word;
}

uint8_t get_saturated(uint32_t word)
{
    word >>= SAT_BIT;   /* bit 28 */
    word &= 0x1;
    return (uint8_t)word;
}

tpg_out_t tpg_step(uint16_t adc, uint16_t pedestal, bool reset)
{
    /* State: 'static' keeps the value between calls (in the FPGA: registers) */
    static int16_t sr[N_TAPS] = {0};   /* shift register: sr[0] = newest sample */
    static int16_t y_prev2 = 0;        /* filter output 2 steps ago */
    static int16_t y_prev1 = 0;        /* filter output 1 step ago  */
    static uint16_t t = 0;             /* BCID counter: 0 .. N_BC-1 */

    tpg_out_t out = {0, 0};

    if (reset)
    {
        for (int k = 0; k < N_TAPS; k++)
        {
            sr[k] = 0;
        }
        y_prev2 = 0;
        y_prev1 = 0;
        t = 0;

        return out;
    }

    /* 1. Pedestal subtraction */
    int16_t corrected = adc - pedestal;

    /* 2. Shift register: move everything one place, put the new sample in sr[0] */
    for(int i = N_TAPS-1; i>0; i--)
    {
        sr[i]=sr[i-1];
    }
    sr[0]=corrected;

    /* 3. FIR filter (same math as filter_fixed) */
    int32_t sum = 0;
    for (int k = 0; k < N_TAPS; k++) {
        sum += weights_fx[k] * sr[k];
    }
    int16_t y = (sum + (1 << (FRAC_BITS - 1))) >> FRAC_BITS;

    /* 4. Peak finder: is y_prev1 a peak? (y is the "next" value) */
    if (y_prev1 > THRESHOLD && y_prev1 > y_prev2 && y_prev1 >= y)
    {
        hit_t h;
        /* BCID of the peak = t - LATENCY, wrapped around the orbit */
        h.bcid = (t >= LATENCY) ? t - LATENCY : t + N_BC - LATENCY;
        h.energy = y_prev1;
        out.valid = 1;
        out.word  = pack_hit(h, CHANNEL_ID);   
    }

    /* 5. Update the state for the next call */
    y_prev2 = y_prev1;
    y_prev1 = y;
    t = (t == N_BC - 1) ? 0 : t + 1;   /* wrap at the end of the orbit */

    return out;
}

/* HLS top function: one call = one clock */
void tpg_top(uint16_t adc, uint16_t pedestal, bool reset, bool *valid, uint32_t *word)
{
    #pragma HLS PIPELINE II=1
    tpg_out_t out = tpg_step(adc, pedestal, reset);
    *valid = out.valid;
    *word  = out.word;
}