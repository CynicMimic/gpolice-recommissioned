#ifndef GP_BENCH_INPUT_H
#define GP_BENCH_INPUT_H
/* ThinkPad T43 benchmark support (docs/T43-BENCHMARK.md). Both are inert
 * unless their environment variable names an absolute path:
 *   GP_FRAME_LOG=/abs/frames.csv   one CSV row per presented frame
 *   GP_BENCH_INPUT=/abs/script     scripted keyboard input for a repeatable flight
 * Call once after the configuration is read, before the window opens. */
void gp_bench_configure(void);
#endif
