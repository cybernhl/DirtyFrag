/*
 * Host test for the LKM selection rules in app/src/main/jni/ko_select.h.
 *
 *   cc -std=gnu11 -Wall -Wextra -Werror -I app/src/main/jni \
 *      tests/ko_select_test.c -o /tmp/ko_select_test && /tmp/ko_select_test
 *
 * CI runs exactly that as the "Native selection logic tests" job. exp.c itself
 * cannot be compiled on a host - bionic-only, all page-cache patching and
 * .incbin blobs - which is why the rules live in a header this file includes.
 * The blob symbols below are stubs; only which table entry gets picked matters.
 */
#include <stdio.h>
#include <string.h>

#include "ko_select.h"

char dfroot_ko_13_5_4_sunstone_start[8], dfroot_ko_13_5_4_sunstone_end[8];
char dfroot_ko_13_5_4_honorx9a_start[8], dfroot_ko_13_5_4_honorx9a_end[8];
char dfroot_ko_14_5_4_274_start[8], dfroot_ko_14_5_4_274_end[8];
char dfroot_ko_15_5_4_295_start[8], dfroot_ko_15_5_4_295_end[8];
char dfroot_ko_14_5_4_254_start[8], dfroot_ko_14_5_4_254_end[8];
char dfroot_ko_14_5_4_254_00509_start[8], dfroot_ko_14_5_4_254_00509_end[8];
char dfroot_ko_14_5_4_249_00499_start[8], dfroot_ko_14_5_4_249_00499_end[8];
char dfroot_ko_12_5_10_start[8],  dfroot_ko_12_5_10_end[8];
char dfroot_ko_13_5_10_start[8],  dfroot_ko_13_5_10_end[8];
char dfroot_ko_13_5_15_start[8],  dfroot_ko_13_5_15_end[8];
char dfroot_ko_14_5_15_start[8],  dfroot_ko_14_5_15_end[8];
char dfroot_ko_14_6_1_start[8],   dfroot_ko_14_6_1_end[8];
char dfroot_ko_15_6_6_start[8],   dfroot_ko_15_6_6_end[8];
char dfroot_ko_16_6_12_start[8],  dfroot_ko_16_6_12_end[8];
char dfroot_ko_17_6_18_start[8],  dfroot_ko_17_6_18_end[8];
char dfroot_ko_10_4_9_start[8],   dfroot_ko_10_4_9_end[8];

static int fails;

/* want == NULL means "whatever gets picked, only the counts matter here". */
static void check_rel(int kmi, int major, int minor, const char *release_str,
                      const char *want, int want_candidates, int want_exact, const char *why)
{
    int candidates = -1, exact = -1;
    const struct KoImage *ko = select_ko_image(kmi, major, minor, release_str, &candidates, &exact);
    char got[32];
    int ok;

    if (ko) snprintf(got, sizeof(got), "android%d-%d.%d",
                     ko->kmi, ko->kver_major, ko->kver_minor);
    else    snprintf(got, sizeof(got), "(none)");

    ok = (!want || (ko && strcmp(got, want) == 0));
    if (want && !ko) ok = 0;
    if (want_candidates >= 0 && candidates != want_candidates) ok = 0;
    if (want_exact >= 0 && exact != want_exact) ok = 0;

    printf("%-4s kernel %d.%d android%-3d (%s) -> %-16s candidates %d exact %d  %s\n",
           ok ? "ok" : "FAIL", major, minor, kmi, release_str ? release_str : "null", got, candidates, exact, why);
    if (!ok) fails++;
}

int main(void)
{
    static const int rows[][3] = {
        {13, 5,  4}, {13, 5,  4}, {14, 5,  4}, {15, 5,  4}, {14, 5,  4}, {14, 5,  4}, {14, 5,  4},
        {12, 5, 10}, {13, 5, 10}, {13, 5, 15}, {14, 5, 15},
        {14, 6,  1}, {15, 6,  6}, {16, 6, 12}, {17, 6, 18},
        {10, 4,  9},
    };
    const size_t nrows = sizeof(rows) / sizeof(rows[0]);
    char want[32];

    /* One row per committed .ko - keep in step with KO_FILES in CMakeLists.txt. */
    if (DFROOT_KO_IMAGE_COUNT != (int)nrows) {
        printf("FAIL table holds %d modules, test lists %zu\n",
               DFROOT_KO_IMAGE_COUNT, nrows);
        fails++;
    }

    /* No two rows may describe the same kernel without release_pattern distinction. */
    for (int i = 0; i < DFROOT_KO_IMAGE_COUNT; i++) {
        for (int j = i + 1; j < DFROOT_KO_IMAGE_COUNT; j++) {
            if (!dfroot_ko_images[i].release_pattern && !dfroot_ko_images[j].release_pattern &&
                dfroot_ko_images[i].kmi == dfroot_ko_images[j].kmi &&
                dfroot_ko_images[i].kver_major == dfroot_ko_images[j].kver_major &&
                dfroot_ko_images[i].kver_minor == dfroot_ko_images[j].kver_minor) {
                printf("FAIL rows %d and %d are the same android%d-%d.%d\n", i, j,
                       dfroot_ko_images[i].kmi, dfroot_ko_images[i].kver_major,
                       dfroot_ko_images[i].kver_minor);
                fails++;
            }
        }
    }

    /* Every shipped module has to be reachable through its own KMI, and the
     * candidate count has to describe the whole kernel line rather than stop at
     * the hit: 5.10 and 5.15 each carry two levels, the rest carry one. */
    for (size_t i = 0; i < nrows; i++) {
        int pair = 0;
        for (size_t k = 0; k < nrows; k++)
            if (rows[k][1] == rows[i][1] && rows[k][2] == rows[i][2]) pair++;

        snprintf(want, sizeof(want), "android%d-%d.%d",
                 rows[i][0], rows[i][1], rows[i][2]);
        check_rel(rows[i][0], rows[i][1], rows[i][2], NULL, want, pair, 1,
                  "a kernel that states its level always gets its own module");
    }

    check_rel(13, 5, 4, "5.4.233-qgki-gfd9e0cbf9fc3", "android13-5.4", 1, 1, "Xiaomi sunstone 5.4.233 matches");
    check_rel(13, 5, 4, "5.4.274-qgki-g6bced53b6b8b", "android13-5.4", 1, 1, "HONOR X9a 5.4.274 matches");
    check_rel(14, 5, 4, "5.4.274-moto-00501-g81277149b75b", "android14-5.4", 1, 1, "Moto G34 5.4.274 matches");
    check_rel(15, 5, 4, "5.4.295-moto-17303-g0a798237fb53", "android15-5.4", 1, 1, "Moto G34 5.4.295 Android 15 matches");
    check_rel(14, 5, 4, "5.4.254-moto-00513-g0ce9abe20871", "android14-5.4", 1, 1, "Moto G34 5.4.254-00513 matches");
    check_rel(14, 5, 4, "5.4.254-moto-00509-g37ced30109f0", "android14-5.4", 1, 1, "Moto G34 5.4.254-00509 matches");
    check_rel(14, 5, 4, "5.4.249-moto-00499-gf626da1d0f69", "android14-5.4", 1, 1, "Moto G34 5.4.249 matches");
    check_rel(10, 4, 9, "4.9.185-g15c0389f9d0d-ab6076840", "android10-4.9", 1, 1, "Pixel 3 4.9.185 matches");

    /* https://github.com/mitschud/DirtyFrag/issues/73 */
    check_rel(17, 6, 6, NULL, "android15-6.6", 1, 0,
          "issue 73: Android 17 read against an android15-6.6 kernel still lands right");
    check_rel(17, 5, 10, NULL, "android13-5.10", 2, 0,
          "but on an ambiguous pair a marketing version picks the nearest level, "
          "not the first row of the table");
    check_rel(99, 5, 15, NULL, "android14-5.15", 2, 0, "absurd level still stays on the kernel line");
    check_rel(12, 5, 15, NULL, "android13-5.15", 2, 0,
          "android12 has no 5.15 module; nearest is android13 and it is flagged inexact");
    check_rel(11, 5, 10, NULL, "android12-5.10", 2, 0, "level below every candidate takes the closest");

    /* The fallback path failing outright must not lose the kernel line. */
    check_rel(0, 5, 10, NULL, "android12-5.10", 2, 0,
          "no kmi at all: oldest module on the line, and the caller says so");
    check_rel(0, 6, 6, NULL, "android15-6.6", 1, 0, "no kmi at all on a single-candidate line");

    check_rel(13, 4, 14, NULL, NULL, 0, 0, "a non-GKI 4.14 kernel is refused, never guessed at");
    check_rel(99, 9, 9, NULL, NULL, 0, 0, "unknown kernel version is refused");

    printf("\n%s\n", fails ? "FAILED" : "all selection cases pass");
    return fails ? 1 : 0;
}
