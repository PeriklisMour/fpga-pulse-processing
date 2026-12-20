#include <stdio.h>
#include "tpg.h"

const double weights[N_TAPS] = {0.25, 0.5, 0.25};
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
                out[i] += weights[k] * in[i-k];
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

    /* 4f. Streaming version must give the same words as the array version */
    uint32_t stream_words[MAX_HITS];
    int n_stream = 0;
    for (int i = 0; i < N_SAMPLES; i++) {
        tpg_out_t out = tpg_step(samples[i], pedestal);    /* one call = one clock */
        if (out.valid && n_stream < MAX_HITS) {
            stream_words[n_stream++] = out.word;
        }
    }
    check(n_stream, n_hits, "stream: number of hits");
    for (int i = 0; i < n_stream; i++) {
        check(stream_words[i], pack_hit(hits[i], CHANNEL_ID), "stream: word");
    }

    
    /* ===== 5. Verdict ===== */
    if (errors == 0) {
        printf("PASS\n");
        return 0;
    }
    printf("FAIL: %d errors\n", errors);
    return 1;
}