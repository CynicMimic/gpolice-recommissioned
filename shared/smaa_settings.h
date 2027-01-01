/* SMAA's settings, the same in both games: shader text placed before
 * SMAA.hlsl (smaa_shader.inc). They are the reference's High preset with its
 * Ultra threshold. High's 0.1 leaves edges with less than 26 of 255 steps of
 * contrast alone, and in these dark cities that is every roof against a road
 * (gp1/docs/NATIVE-SMAA.md#threshold, 1 January 2027).
 *
 * Do not lower it further without looking at the pixel light: its steps are
 * 0.03 to 0.04 on the brightest pavement, and SMAA would smooth them. */
#ifndef SHARED_SMAA_SETTINGS_H
#define SHARED_SMAA_SETTINGS_H
#define SHARED_SMAA_SETTINGS \
    "#define SMAA_THRESHOLD 0.05\n" \
    "#define SMAA_MAX_SEARCH_STEPS 16\n" \
    "#define SMAA_MAX_SEARCH_STEPS_DIAG 8\n" \
    "#define SMAA_CORNER_ROUNDING 25\n"
#endif
