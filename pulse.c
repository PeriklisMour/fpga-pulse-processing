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


int main(void)
{
    printf("----- ORIGINAL SAMPLES -----\n");
    /* ADC samples: baseline around 100, then a pulse */
    uint16_t samples[N_SAMPLES] = {100, 112, 90, 106, 95, 280, 700, 900, 680, 430, 250, 150, 108, 97, 98, 103, 200, 450, 380, 220, 140, 110, 101, 99};

    for (int i = 0; i < N_SAMPLES; i++)
    {
        printf("sample %2d: %4u ", i, samples[i]);

        for (int k = 0; k < samples[i]/50; k++)
        {
            printf("*");
        }
        printf("\n");
    }

    printf("\n----- CORRECTED SAMPLES -----\n");
    /* Compute the pedestal */
    uint16_t pedestal = compute_pedestal(samples);
    printf("pedestal = %u\n", pedestal);

    /* Correct the samples */
    int16_t corrected[N_SAMPLES];
    subtract_pedestal(samples, corrected, pedestal);
    for (int i = 0; i < N_SAMPLES; i++)
    {
        printf("sample %2d: %4d ", i, corrected[i]);

        for (int k = 0; k < corrected[i]/50; k++)
        {
            printf("*");
        }
        printf("\n");
    }

    hit_t hits[MAX_HITS];
    int n_hits = find_hits(corrected, THRESHOLD, 0, hits);

    for (int i = 0; i < n_hits; i++) 
    {
        printf("hit %d: bcid = %d, energy = %d\n", i, hits[i].bcid, hits[i].energy);
    }
    printf("\n----- CORRECTED vs FILTERED SAMPLES -----\n");
    double filtered[N_SAMPLES];
    filter_double(corrected, filtered);

    int16_t filtered_fx[N_SAMPLES];
    filter_fixed(corrected, filtered_fx);
    for (int i = 0; i < N_SAMPLES; i++) 
    {
        printf("sample %2d: %5d  %7.2f  %5d\n", i, corrected[i], filtered[i], filtered_fx[i]);
    }

    hit_t hits_filtered[MAX_HITS];
    int n_hits_filtered = find_hits(filtered_fx, THRESHOLD, FILTER_DELAY, hits_filtered);

    for (int i = 0; i < n_hits_filtered; i++) 
    {
        printf("hit %d: bcid = %d, energy = %d\n", i, hits_filtered[i].bcid, hits_filtered[i].energy);
    }
    uint32_t word[MAX_HITS];
    for(int i = 0; i < n_hits_filtered; i++)
    {
        word[i] = pack_hit(hits_filtered[i], CHANNEL_ID);
        printf("word = 0x%08X \n", word[i]);
    }
    for(int i = 0; i < n_hits_filtered; i++)
    {
        printf("word = 0x%08X -> channel %u, bcid %u, energy %u, saturated %u\n", word[i], get_channel(word[i]), get_bcid(word[i]), get_energy(word[i]), get_saturated(word[i]));
    }

    /* TEST */
    hit_t test = {9, 5000};
    uint32_t test_word = pack_hit(test, CHANNEL_ID);
    printf("test_word = 0x%08X -> channel %u, bcid %u, energy %u, saturated %u\n", test_word, get_channel(test_word), get_bcid(test_word), get_energy(test_word), get_saturated(test_word));

    hit_t test2 = {9, -5};
    uint32_t test_word2 = pack_hit(test2, CHANNEL_ID);
    printf("test_word2 = 0x%08X -> channel %u, bcid %u, energy %u, saturated %u\n", test_word2, get_channel(test_word2), get_bcid(test_word2), get_energy(test_word2), get_saturated(test_word2));
    return 0;
}