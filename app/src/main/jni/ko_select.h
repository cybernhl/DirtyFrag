/*
 * Which embedded LKM to patch into the ko_target, given what the running kernel
 * and the system properties say about the device.
 *
 * This is a header, split out of exp.c, for one reason: exp.c cannot be
 * compiled anywhere but against the Android NDK - it is page-cache patching,
 * raw symbol offsets and .incbin blobs - so the matching rules below would
 * otherwise have no test. tests/ko_select_test.c includes this file and drives
 * it with stub blobs, and CI runs it as "Native selection logic tests".
 */
#ifndef DFROOT_KO_SELECT_H
#define DFROOT_KO_SELECT_H

#include <stddef.h>
#include <string.h>

struct KoImage {
    int kmi;
    int kver_major, kver_minor;
    const char *release_pattern;
    const char *start, *end;
};

/* Defined by the .incbin block in exp.c; the host test supplies its own stubs. */
extern char dfroot_ko_13_5_4_sunstone_start[], dfroot_ko_13_5_4_sunstone_end[];
extern char dfroot_ko_13_5_4_honorx9a_start[], dfroot_ko_13_5_4_honorx9a_end[];
extern char dfroot_ko_14_5_4_274_start[], dfroot_ko_14_5_4_274_end[];
extern char dfroot_ko_15_5_4_295_start[], dfroot_ko_15_5_4_295_end[];
extern char dfroot_ko_14_5_4_254_start[], dfroot_ko_14_5_4_254_end[];
extern char dfroot_ko_14_5_4_254_00509_start[], dfroot_ko_14_5_4_254_00509_end[];
extern char dfroot_ko_14_5_4_249_00499_start[], dfroot_ko_14_5_4_249_00499_end[];
extern char dfroot_ko_12_5_10_start[],  dfroot_ko_12_5_10_end[];
extern char dfroot_ko_13_5_10_start[], dfroot_ko_13_5_10_end[];
extern char dfroot_ko_13_5_15_start[], dfroot_ko_13_5_15_end[];
extern char dfroot_ko_14_5_15_start[], dfroot_ko_14_5_15_end[];
extern char dfroot_ko_14_6_1_start[],  dfroot_ko_14_6_1_end[];
extern char dfroot_ko_15_6_6_start[],  dfroot_ko_15_6_6_end[];
extern char dfroot_ko_16_6_12_start[], dfroot_ko_16_6_12_end[];
extern char dfroot_ko_17_6_18_start[], dfroot_ko_17_6_18_end[];
extern char dfroot_ko_10_4_9_start[],  dfroot_ko_10_4_9_end[];

static const struct KoImage dfroot_ko_images[] = {
    {13,  5,  4, "5.4.233",       dfroot_ko_13_5_4_sunstone_start, dfroot_ko_13_5_4_sunstone_end},
    {13,  5,  4, "g6bced53b6b8b", dfroot_ko_13_5_4_honorx9a_start, dfroot_ko_13_5_4_honorx9a_end},
    {14,  5,  4, "5.4.274",       dfroot_ko_14_5_4_274_start,      dfroot_ko_14_5_4_274_end},
    {15,  5,  4, "5.4.295",       dfroot_ko_15_5_4_295_start,      dfroot_ko_15_5_4_295_end},
    {14,  5,  4, "00513",   dfroot_ko_14_5_4_254_start, dfroot_ko_14_5_4_254_end},
    {14,  5,  4, "00509",   dfroot_ko_14_5_4_254_00509_start, dfroot_ko_14_5_4_254_00509_end},
    {14,  5,  4, "00499",   dfroot_ko_14_5_4_249_00499_start, dfroot_ko_14_5_4_249_00499_end},
    {12,  5, 10, NULL,      dfroot_ko_12_5_10_start,  dfroot_ko_12_5_10_end},
    {13,  5, 10, NULL,      dfroot_ko_13_5_10_start,  dfroot_ko_13_5_10_end},
    {13,  5, 15, NULL,      dfroot_ko_13_5_15_start,  dfroot_ko_13_5_15_end},
    {14,  5, 15, NULL,      dfroot_ko_14_5_15_start,  dfroot_ko_14_5_15_end},
    {14,  6,  1, NULL,      dfroot_ko_14_6_1_start,   dfroot_ko_14_6_1_end},
    {15,  6,  6, NULL,      dfroot_ko_15_6_6_start,   dfroot_ko_15_6_6_end},
    {16,  6, 12, NULL,      dfroot_ko_16_6_12_start,  dfroot_ko_16_6_12_end},
    {17,  6, 18, NULL,      dfroot_ko_17_6_18_start,  dfroot_ko_17_6_18_end},
    {10,  4,  9, "4.9.185", dfroot_ko_10_4_9_start,   dfroot_ko_10_4_9_end},
};

#define DFROOT_KO_IMAGE_COUNT ((int)(sizeof(dfroot_ko_images) / sizeof(dfroot_ko_images[0])))

static const struct KoImage *select_ko_image(int kmi, int major, int minor,
                                             const char *release_str,
                                             int *candidates, int *exact)
{
    const struct KoImage *hit = NULL, *best = NULL;
    int best_dist = 0, n = 0;

    if (candidates) *candidates = 0;
    if (exact) *exact = 0;

    for (int i = 0; i < DFROOT_KO_IMAGE_COUNT; i++) {
        const struct KoImage *c = &dfroot_ko_images[i];
        int d;

        if (c->kver_major != major || c->kver_minor != minor) continue;
        n++;

        if (release_str && c->release_pattern && strstr(release_str, c->release_pattern) != NULL) {
            if (candidates) *candidates = 1;
            if (exact) *exact = 1;
            return c;
        }

        if (c->kmi == kmi && !hit) hit = c;
        d = c->kmi > kmi ? c->kmi - kmi : kmi - c->kmi;
        if (!best || d < best_dist || (d == best_dist && c->kmi < best->kmi)) {
            best = c;
            best_dist = d;
        }
    }

    if (candidates) *candidates = n;
    if (!n) return NULL;
    if (exact) *exact = (hit != NULL);
    return hit ? hit : best;
}

#endif /* DFROOT_KO_SELECT_H */
