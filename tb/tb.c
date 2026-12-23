#include <stdio.h>
#include "../src/tpg.h"

int errors = 0;


void filter_double(const int16_t in[N_SAMPLES], double out[N_SAMPLES])
{
    for (int i = 0; i < N_SAMPLES; i++)
    {
        out[i] = 0.0;
        for (int k = 0; k < N_TAPS; k++)
        {
            if (i-k >= 0)
            {
                out[i] += weights_fx[k] / (double)(1 << FRAC_BITS) * in[i-k];
            }
        }
    }
}

void check(int got, int expected, const char *name)
{
    if (got != expected) {
        printf("FAIL %s: got %d, expected %d\n", name, got, expected);
        errors++;
    }
}

/* ================= Random stream test ================= */

#define N_ORBIT    3564   /* samples per run: one LHC orbit */
#define N_RUNS     50
#define PED_TRUE   100    /* known pedestal (from calibration) */
#define AMP_MIN    200
#define AMP_MAX    3000
#define SPACING    20     /* one pulse every ~20 samples */
#define SHAPE_LEN  7
#define SHAPE_PEAK 2      /* index of the maximum in shape[] */

const double shape[SHAPE_LEN] = {0.22, 0.75, 1.00, 0.72, 0.41, 0.19, 0.06};

/* xorshift32: a simple, repeatable random number generator */
uint32_t rng_state = 12345;

uint32_t rng_next(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

/* Fill adc[] with pedestal + noise + pulses.
   truth_amp[p] = amplitude of the pulse whose peak is at sample p, else 0.
   Returns the number of pulses. */
int generate_orbit(uint16_t adc[N_ORBIT], uint16_t truth_amp[N_ORBIT])
{
    double signal[N_ORBIT];
    int n_pulses = 0;

    for (int i = 0; i < N_ORBIT; i++) {
        signal[i] = 0.0;
        truth_amp[i] = 0;
    }

    for (int start = 0; start + SPACING < N_ORBIT; start += SPACING) {
        int pos = start + rng_next() % 6;
        int amp = AMP_MIN + rng_next() % (AMP_MAX - AMP_MIN + 1);
        for (int j = 0; j < SHAPE_LEN; j++) {
            signal[pos + j] = amp * shape[j];
        }
        truth_amp[pos + SHAPE_PEAK] = amp;
        n_pulses++;
    }

    for (int i = 0; i < N_ORBIT; i++) {
        int noise = (int)(rng_next() % 21) - 10;              /* -10 .. +10 */
        int value = (int)(PED_TRUE + signal[i] + 0.5) + noise;
        if (value < 0)    value = 0;
        if (value > 4095) value = 4095;                       /* 12-bit ADC */
        adc[i] = value;
    }
    return n_pulses;
}

void test_random_stream(void)
{
    /* the filter lowers the peak: energy = gain * amplitude */
    double gain = 0.0;
    for (int k = 0; k < N_TAPS; k++) 
    {
        gain += weights_fx[k] / (double)(1 << FRAC_BITS) * shape[SHAPE_PEAK + 1 - k];
    }
    uint16_t adc[N_ORBIT];
    uint16_t truth_amp[N_ORBIT];
    int pulses = 0, found = 0, fakes = 0;
    double max_err = 0.0;
    bool out_valid;                                            /* new */
    uint32_t out_word;                                         /* new */

    for (int run = 0; run < N_RUNS; run++) {
        pulses += generate_orbit(adc, truth_amp);
        tpg_top(0, 0, true, &out_valid, &out_word);            /* reset */

        for (int t = 0; t < N_ORBIT; t++) {
            tpg_top(adc[t], PED_TRUE, false, &out_valid, &out_word);
            if (out_valid) {
                int b = get_bcid(out_word);
                int e = get_energy(out_word);
                if (truth_amp[b] > 0) {                        /* a real pulse is here */
                    found++;
                    double err = e - gain * truth_amp[b];
                    if (err < 0) err = -err;
                    if (err > max_err) max_err = err;
                } else {
                    fakes++;
                }
            }
        }
    }

    printf("pulses %d, found %d, missed %d, fakes %d, max energy error %.1f\n",
           pulses, found, pulses - found, fakes, max_err);
    check(pulses - found, 0, "stream: missed pulses");
    check(fakes, 0, "stream: fake hits");
    if (max_err > 12.0) {
        printf("FAIL stream: energy error %.1f > 12\n", max_err);
        errors++;
    }
}

/* ================= BCID wrap test ================= */

/* Pulses around the end of an orbit: the BCID must go 3563 -> 0 */
void test_bcid_wrap(void)
{
    const int peak[3]     = {N_BC - 14, N_BC - 1, N_BC + 10};   /* sample of each peak */
    const int expected[3] = {N_BC - 14, N_BC - 1, 10};          /* BCID we expect */
    bool out_valid;
    uint32_t out_word;
    int n = 0;

    tpg_top(0, 0, true, &out_valid, &out_word);                 /* reset */
    for (int i = 0; i < N_BC + 30; i++) {
        double signal = 0.0;
        for (int p = 0; p < 3; p++) {
            int j = i - peak[p] + SHAPE_PEAK;                   /* position inside the shape */
            if (j >= 0 && j < SHAPE_LEN) {
                signal += 1000 * shape[j];
            }
        }
        uint16_t adc = (uint16_t)(PED_TRUE + signal + 0.5);
        tpg_top(adc, PED_TRUE, false, &out_valid, &out_word);
        if (out_valid) {
            if (n < 3) {
                check(get_bcid(out_word), expected[n], "wrap: bcid");
            }
            n++;
        }
    }
    check(n, 3, "wrap: number of hits");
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
    check(hits[0].energy, (int)(filtered[hits[0].bcid + FILTER_DELAY] + 0.5), "hit 0 energy");
    check(hits[1].bcid,   17,  "hit 1 bcid");
    check(hits[1].energy, (int)(filtered[hits[1].bcid + FILTER_DELAY] + 0.5), "hit 1 energy");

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

    /* 4f. Streaming version must give the same words as the array version */
    uint32_t stream_words[MAX_HITS];
    int n_stream = 0;
    bool out_valid;
    uint32_t out_word;

    tpg_top(0, 0, true, &out_valid, &out_word);                    /* reset */
    for (int i = 0; i < N_SAMPLES; i++) {
        tpg_top(samples[i], pedestal, false, &out_valid, &out_word);   /* one call = one clock */
        if (out_valid && n_stream < MAX_HITS) {
            stream_words[n_stream++] = out_word;
        }
    }
    check(n_stream, n_hits, "stream: number of hits");
    for (int i = 0; i < n_stream; i++) {
        check(stream_words[i], pack_hit(hits[i], CHANNEL_ID), "stream: word");
    }

    /* 4g. Thousands of random pulses */
    test_random_stream();
    /* 4h. BCID wrap-around at the end of the orbit */
    test_bcid_wrap();
    
    /* ===== 5. Verdict ===== */
    if (errors == 0) {
        printf("PASS\n");
        return 0;
    }
    printf("FAIL: %d errors\n", errors);
    return 1;
}