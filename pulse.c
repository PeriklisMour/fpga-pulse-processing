#include <stdio.h>
#include <stdint.h>

#define N_SAMPLES 24
#define N_PED 4
#define MAX_HITS  4
#define THRESHOLD 50
#define N_TAPS 3
#define FRAC_BITS 8       /* weights are scaled by 2^8 = 256 */
#define FILTER_DELAY 1   /* the filter delays the signal by 1 sample */
#define ENERGY_MAX 0xFFF   /* 4095: largest value in 12 bits */
#define SAT_BIT    28      /* flag: energy was saturated */
#define CHANNEL_ID 5

const int16_t weights_fx[N_TAPS] = {64, 128, 64};   /* 0.25, 0.5, 0.25 */
const double weights[N_TAPS] = {0.25, 0.5, 0.25};

    

typedef struct {
    int     bcid;     /* when: sample number */
    int16_t energy;   /* how much: pulse height */
} hit_t;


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

void filter_double(const int16_t in[N_SAMPLES], double out[N_SAMPLES])
{
    for (int i = 0; i < N_SAMPLES; i++)
    {
        out[i] = 0.0;
        for (int k = 0; k < N_TAPS; k++)
        {
            if (i-k >= 0)
            {
                out[i] += weights[k] * in[i-k];
            }
        }
    }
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

int errors = 0;

void check(int got, int expected, const char *name)
{
    if (got != expected) {
        printf("FAIL %s: got %d, expected %d\n", name, got, expected);
        errors++;
    }
}

int main(void)
{
    /* ===== 1. Input data ===== */
    uint16_t samples[N_SAMPLES] = {100, 112, 90, 106, 95, 280, 700, 900, 680, 430, 250, 150,
                                   108, 97, 98, 103, 200, 450, 380, 220, 140, 110, 101, 99};

    /* ===== 2. Run the design (this is what goes to the FPGA) ===== */
    uint16_t pedestal = compute_pedestal(samples);


    int16_t corrected[N_SAMPLES];
    subtract_pedestal(samples, corrected, pedestal);

    
    int16_t filtered_fx[N_SAMPLES];
    filter_fixed(corrected, filtered_fx);


    hit_t hits[MAX_HITS];
    int n_hits = find_hits(filtered_fx, THRESHOLD, FILTER_DELAY, hits);

    
    /* ===== 3. Golden model (testbench only) ===== */
    double filtered[N_SAMPLES];
    filter_double(corrected, filtered);


    /* ===== 4. Checks ===== */

    /* 4a. Pedestal */
    check(pedestal, 102, "pedestal");

    /* 4b. Hits */
    check(n_hits, 2, "number of hits");
    check(hits[0].bcid,   7,   "hit 0 bcid");
    check(hits[0].energy, 693, "hit 0 energy");
    check(hits[1].bcid,   17,  "hit 1 bcid");
    check(hits[1].energy, 268, "hit 1 energy");

    /* 4c. Pack -> unpack gives back the same hit */
    for (int i = 0; i < n_hits; i++) {
        uint32_t word = pack_hit(hits[i], CHANNEL_ID);
        check(get_bcid(word),      hits[i].bcid,   "round-trip bcid");
        check(get_energy(word),    hits[i].energy, "round-trip energy");
        check(get_channel(word),   CHANNEL_ID,     "round-trip channel");
        check(get_saturated(word), 0,              "round-trip saturated");
    }

     /* 4d. Edge cases of pack_hit */
    hit_t big = {9, 5000};
    uint32_t w_big = pack_hit(big, CHANNEL_ID);
    check(get_energy(w_big),    4095, "5000: energy");
    check(get_saturated(w_big), 1,    "5000: saturated");

    hit_t edge = {9, 4095};
    uint32_t w_edge = pack_hit(edge, CHANNEL_ID);
    check(get_energy(w_edge),    4095, "4095: energy");
    check(get_saturated(w_edge), 0,    "4095: saturated");

    hit_t neg = {9, -5};
    uint32_t w_neg = pack_hit(neg, CHANNEL_ID);
    check(get_energy(w_neg),    0, "-5: energy");
    check(get_saturated(w_neg), 0, "-5: saturated");

    /* 4e. Fixed-point vs double: difference at most 0.5 */
    for (int i = 0; i < N_SAMPLES; i++) {
        double diff = filtered_fx[i] - filtered[i];
        if (diff < 0) {
            diff = -diff;
        }
        if (diff > 0.5) {
            printf("FAIL filter sample %d: fixed %d, double %.2f\n", i, filtered_fx[i], filtered[i]);
            errors++;
        }
    }   


    
    /* ===== 5. Verdict ===== */
    if (errors == 0) {
        printf("PASS\n");
        return 0;
    }
    printf("FAIL: %d errors\n", errors);
    return 1;
}