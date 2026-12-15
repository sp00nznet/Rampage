/*
 * Standalone regression test for Rampage: World Tour func_8002DA90
 * (0x8002DA90..0x8002DB67) against the production RECOMP_FUNC symbol.
 *
 * Link this translation unit with either the restored original generated C
 * function or src/wt_stubs.c (baseline no-op, expected to fail these tests).
 *
 * All fixed RDRAM addresses come from the ROM function body. RDRAM is accessed
 * using the same big-endian N64 halfword/word layout as recomp.h's MEM_H/MEM_W
 * macros (XOR-2 halfword lane, native host word).
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "recomp.h"

#define RDRAM_SIZE 0x00800000u
#define KSEG0_BASE 0x80000000u

/* State struct base used by func_8002DA90: 0x800BF7E8. */
#define ADDR_TICK_5E 0x800BF846u /* +0x5E: saturating per-call tick */
#define ADDR_MODE_60 0x800BF848u /* +0x60: cleared on inactive/zero-camera */
#define ADDR_COUNTDOWN_62 0x800BF84Au /* +0x62: active camera countdown */
#define ADDR_DELTA_64 0x800BF84Cu     /* +0x64: camera step delta (D) */
#define ADDR_FLAG_B784 0x800DB784u    /* active-path gate flag 0 */
#define ADDR_FLAG_B786 0x800DB786u    /* active-path gate flag 1 */
#define ADDR_CAMERA_C0618 0x800C0618u /* camera/output value (32-bit) */

extern void func_8002DA90(uint8_t *rdram, recomp_context *ctx);

typedef struct {
  uint16_t tick_5e;
  uint16_t mode_60;
  uint16_t countdown_62;
  uint16_t delta_64;
  uint16_t flag_b784;
  uint16_t flag_b786;
  uint32_t camera_c0618;
} game_state;

static uint8_t g_rdram[RDRAM_SIZE];
static uint8_t g_expected[RDRAM_SIZE];
static const char *g_current_test = "";
static int g_tests_run;
static int g_tests_failed;

/* MEM_H/MEM_HU-compatible halfword access (XOR 2 mirrors recomp.h). */
static uint16_t ram_read_u16(const uint8_t *ram, uint32_t vaddr) {
  uint16_t value;
  uint32_t offset = vaddr - KSEG0_BASE;
  memcpy(&value, ram + (offset ^ 2u), sizeof value);
  return value;
}

static void ram_write_u16(uint8_t *ram, uint32_t vaddr, uint16_t value) {
  uint32_t offset = vaddr - KSEG0_BASE;
  memcpy(ram + (offset ^ 2u), &value, sizeof value);
}

/* MEM_W-compatible native 32-bit word access. */
static uint32_t ram_read_u32(const uint8_t *ram, uint32_t vaddr) {
  uint32_t value;
  uint32_t offset = vaddr - KSEG0_BASE;
  memcpy(&value, ram + offset, sizeof value);
  return value;
}

static void ram_write_u32(uint8_t *ram, uint32_t vaddr, uint32_t value) {
  uint32_t offset = vaddr - KSEG0_BASE;
  memcpy(ram + offset, &value, sizeof value);
}

static void fill_rdram_pattern(void) {
  for (uint32_t i = 0; i < RDRAM_SIZE; ++i) {
    g_rdram[i] = (uint8_t)((i * 37u) ^ (i >> 8) ^ 0x5Au);
  }
}

static game_state setup_state(uint16_t tick_5e, uint16_t mode_60,
                              uint16_t countdown_62, uint16_t delta_64,
                              uint16_t flag_b784, uint16_t flag_b786,
                              uint32_t camera_c0618) {
  fill_rdram_pattern();

  game_state state;
  state.tick_5e = tick_5e;
  state.mode_60 = mode_60;
  state.countdown_62 = countdown_62;
  state.delta_64 = delta_64;
  state.flag_b784 = flag_b784;
  state.flag_b786 = flag_b786;
  state.camera_c0618 = camera_c0618;

  ram_write_u16(g_rdram, ADDR_TICK_5E, state.tick_5e);
  ram_write_u16(g_rdram, ADDR_MODE_60, state.mode_60);
  ram_write_u16(g_rdram, ADDR_COUNTDOWN_62, state.countdown_62);
  ram_write_u16(g_rdram, ADDR_DELTA_64, state.delta_64);
  ram_write_u16(g_rdram, ADDR_FLAG_B784, state.flag_b784);
  ram_write_u16(g_rdram, ADDR_FLAG_B786, state.flag_b786);
  ram_write_u32(g_rdram, ADDR_CAMERA_C0618, state.camera_c0618);

  /* Neighbour sentinels catch off-by-one halfword/word writes. */
  ram_write_u16(g_rdram, ADDR_TICK_5E - 2u, 0xA55Au);
  ram_write_u16(g_rdram, ADDR_DELTA_64 + 2u, 0x5AA5u);
  ram_write_u16(g_rdram, ADDR_FLAG_B784 - 2u, 0xA55Au);
  ram_write_u16(g_rdram, ADDR_FLAG_B786 + 2u, 0x5AA5u);
  ram_write_u32(g_rdram, ADDR_CAMERA_C0618 - 4u, 0xA55A5AA5u);
  ram_write_u32(g_rdram, ADDR_CAMERA_C0618 + 4u, 0x5AA5A55Au);

  return state;
}

static int invoke_and_expect(const char *test_name, int line,
                             game_state expected) {
  /* Snapshot input RDRAM, then write only expected memory side effects. */
  memcpy(g_expected, g_rdram, sizeof g_expected);
  ram_write_u16(g_expected, ADDR_TICK_5E, expected.tick_5e);
  ram_write_u16(g_expected, ADDR_MODE_60, expected.mode_60);
  ram_write_u16(g_expected, ADDR_COUNTDOWN_62, expected.countdown_62);
  ram_write_u16(g_expected, ADDR_DELTA_64, expected.delta_64);
  ram_write_u16(g_expected, ADDR_FLAG_B784, expected.flag_b784);
  ram_write_u16(g_expected, ADDR_FLAG_B786, expected.flag_b786);
  ram_write_u32(g_expected, ADDR_CAMERA_C0618, expected.camera_c0618);

  recomp_context ctx;
  memset(&ctx, 0, sizeof ctx);
  func_8002DA90(g_rdram, &ctx);

  uint16_t tick = ram_read_u16(g_rdram, ADDR_TICK_5E);
  if (tick != expected.tick_5e) {
    printf("  FAIL %s:%d: tick_5e expected 0x%04X got 0x%04X\n", test_name,
           line, (unsigned)expected.tick_5e, (unsigned)tick);
    return 0;
  }
  uint16_t mode = ram_read_u16(g_rdram, ADDR_MODE_60);
  if (mode != expected.mode_60) {
    printf("  FAIL %s:%d: mode_60 expected 0x%04X got 0x%04X\n", test_name,
           line, (unsigned)expected.mode_60, (unsigned)mode);
    return 0;
  }
  uint16_t countdown = ram_read_u16(g_rdram, ADDR_COUNTDOWN_62);
  if (countdown != expected.countdown_62) {
    printf("  FAIL %s:%d: countdown_62 expected 0x%04X got 0x%04X\n", test_name,
           line, (unsigned)expected.countdown_62, (unsigned)countdown);
    return 0;
  }
  uint16_t delta = ram_read_u16(g_rdram, ADDR_DELTA_64);
  if (delta != expected.delta_64) {
    printf("  FAIL %s:%d: delta_64 expected 0x%04X got 0x%04X\n", test_name,
           line, (unsigned)expected.delta_64, (unsigned)delta);
    return 0;
  }
  uint16_t flag0 = ram_read_u16(g_rdram, ADDR_FLAG_B784);
  if (flag0 != expected.flag_b784) {
    printf("  FAIL %s:%d: flag_b784 expected 0x%04X got 0x%04X\n", test_name,
           line, (unsigned)expected.flag_b784, (unsigned)flag0);
    return 0;
  }
  uint16_t flag1 = ram_read_u16(g_rdram, ADDR_FLAG_B786);
  if (flag1 != expected.flag_b786) {
    printf("  FAIL %s:%d: flag_b786 expected 0x%04X got 0x%04X\n", test_name,
           line, (unsigned)expected.flag_b786, (unsigned)flag1);
    return 0;
  }
  uint32_t camera = ram_read_u32(g_rdram, ADDR_CAMERA_C0618);
  if (camera != expected.camera_c0618) {
    printf("  FAIL %s:%d: camera_c0618 expected 0x%08X got 0x%08X\n", test_name,
           line, (unsigned)expected.camera_c0618, (unsigned)camera);
    return 0;
  }

  /* Full 8 MiB comparison proves no other RDRAM byte was touched. */
  if (memcmp(g_rdram, g_expected, sizeof g_rdram) != 0) {
    for (uint32_t i = 0; i < RDRAM_SIZE; ++i) {
      if (g_rdram[i] != g_expected[i]) {
        printf("  FAIL %s:%d: unexpected RDRAM side effect at offset 0x%06X "
               "(vaddr 0x%08X): expected 0x%02X got 0x%02X\n",
               test_name, line, (unsigned)i, (unsigned)(KSEG0_BASE + i),
               (unsigned)g_expected[i], (unsigned)g_rdram[i]);
        break;
      }
    }
    return 0;
  }
  return 1;
}

#define INVOKE_EXPECT(expected_state)                                          \
  do {                                                                         \
    if (!invoke_and_expect(g_current_test, __LINE__, (expected_state))) {      \
      ++g_tests_failed;                                                        \
      return;                                                                  \
    }                                                                          \
  } while (0)

static void test_tick_counter_decrements_and_saturates(void) {
  game_state cur = setup_state(3, 0x1111u, 0x2222u, 0x3333u, 0, 0, 0xDEADBEEFu);
  for (int call = 0; call < 4; ++call) {
    game_state expected = cur;
    if (expected.tick_5e != 0) {
      expected.tick_5e = (uint16_t)(expected.tick_5e - 1u);
    }
    expected.mode_60 = 0;
    expected.delta_64 = 0;
    INVOKE_EXPECT(expected);
    cur = expected;
  }

  /* High 16-bit tick value decrements normally (0xFFFF -> 0xFFFE). */
  cur = setup_state(0xFFFFu, 0, 0, 0, 0, 0, 0);
  game_state expected = cur;
  expected.tick_5e = 0xFFFEu;
  INVOKE_EXPECT(expected);
}

static void test_inactive_flags_clear_mode_and_delta(void) {
  game_state cur = setup_state(9, 0xABCDu, 30, 9, 0, 0, 0x12345678u);
  game_state expected = cur;
  expected.tick_5e = 8;
  expected.mode_60 = 0;
  expected.delta_64 = 0;
  /* countdown_62 and camera_c0618 must be preserved. */
  INVOKE_EXPECT(expected);
}

static void test_either_active_flag_enables_camera_update(void) {
  const uint16_t combos[3][2] = {
      {1, 0},
      {0, 1},
      {1, 1},
  };
  for (int i = 0; i < 3; ++i) {
    game_state cur =
        setup_state(0, 0x1357u, 2, 3, combos[i][0], combos[i][1], 0x00100000u);
    game_state expected = cur;
    expected.countdown_62 = 1;
    /* t1=1 is odd: camera -= delta << 16 = 0x00030000. */
    expected.camera_c0618 = 0x000D0000u;
    INVOKE_EXPECT(expected);
  }
}

static void test_zero_camera_clears_mode_and_delta(void) {
  game_state cur = setup_state(7, 0xBEEFu, 30, 9, 1, 0, 0);
  game_state expected = cur;
  expected.tick_5e = 6;
  expected.mode_60 = 0;
  expected.delta_64 = 0;
  /* countdown_62 must be preserved. */
  INVOKE_EXPECT(expected);
}

static void test_high_bound_0xFFE80000_is_allowed(void) {
  game_state cur = setup_state(0, 0xCAFEu, 2, 1, 1, 1, 0xFFE80000u);
  game_state expected = cur;
  expected.countdown_62 = 1;
  /* One below the rejection threshold is accepted: odd step subtracts 0x10000.
   */
  expected.camera_c0618 = 0xFFE70000u;
  INVOKE_EXPECT(expected);
}

static void test_high_bounds_0xFFE80001_and_max_clear_delta_only(void) {
  const uint32_t cameras[] = {
      0xFFE80001u,
      0xFFFFFFFFu,
  };
  for (int i = 0; i < 2; ++i) {
    game_state cur = setup_state(5, 0xCAFEu, 17, 9, 1, 0, cameras[i]);
    game_state expected = cur;
    expected.tick_5e = 4;
    expected.delta_64 = 0;
    /* mode_60, countdown_62, camera_c0618 are untouched on this path. */
    INVOKE_EXPECT(expected);
  }
}

static void test_odd_even_camera_updates_and_wrap(void) {
  game_state cur = setup_state(0, 0x1111u, 2, 0x1234u, 1, 0, 0x10000000u);
  game_state expected = cur;
  expected.countdown_62 = 1;
  /* t1=1 odd subtracts 0x12340000 with 32-bit wrap. */
  expected.camera_c0618 = 0xFDCC0000u;
  INVOKE_EXPECT(expected);

  game_state expected2 = expected;
  expected2.countdown_62 = 0;
  /* t1=0 even adds 0x12340000 back and restores the original value. */
  expected2.camera_c0618 = 0x10000000u;
  INVOKE_EXPECT(expected2);
}

static void test_countdown_30_to_zero_clears_delta_on_call_31(void) {
  game_state cur = setup_state(0, 0x2468u, 30, 9, 1, 0, 0x01000000u);
  const uint32_t initial_camera = cur.camera_c0618;

  for (int call = 1; call <= 30; ++call) {
    game_state expected = cur;
    uint16_t next_countdown = (uint16_t)(cur.countdown_62 - 1u);
    expected.countdown_62 = next_countdown;
    uint32_t step = (uint32_t)cur.delta_64 << 16;
    expected.camera_c0618 = (next_countdown & 1u)
                                ? (uint32_t)(cur.camera_c0618 - step)
                                : (uint32_t)(cur.camera_c0618 + step);
    INVOKE_EXPECT(expected);
    cur = expected;
  }

  if (cur.countdown_62 != 0 || cur.camera_c0618 != initial_camera ||
      cur.delta_64 != 9) {
    printf("  FAIL %s: countdown sequence did not end at expected state\n",
           g_current_test);
    ++g_tests_failed;
    return;
  }

  /* Call 31 sees countdown 0 and D=9 >= 9: clears D, leaves camera alone. */
  game_state after_call_31 = cur;
  after_call_31.delta_64 = 0;
  INVOKE_EXPECT(after_call_31);
}

static void test_zero_countdown_delta_8_is_preserved(void) {
  game_state cur = setup_state(1, 0x7777u, 0, 8, 1, 0, 0x12345678u);
  game_state expected = cur;
  expected.tick_5e = 0;
  /* D=8 is below the >=9 clear threshold and must remain 8. */
  INVOKE_EXPECT(expected);

  /* Second call is a true no-memory-change path: full-RAM compare verifies it.
   */
  game_state unchanged = expected;
  INVOKE_EXPECT(unchanged);
}

static void test_zero_countdown_delta_9_and_above_are_cleared(void) {
  const uint16_t deltas[] = {
      9,
      10,
      0xFFFFu,
  };
  for (int i = 0; i < 3; ++i) {
    game_state cur = setup_state(1, 0x7777u, 0, deltas[i], 1, 0, 0x12345678u);
    game_state expected = cur;
    expected.tick_5e = 0;
    expected.delta_64 = 0;
    INVOKE_EXPECT(expected);
  }
}

static void run_test(const char *name, void (*test_function)(void)) {
  ++g_tests_run;
  int failed_before = g_tests_failed;
  g_current_test = name;
  test_function();
  if (g_tests_failed == failed_before) {
    printf("PASS %s\n", name);
  } else {
    printf("FAIL %s\n", name);
  }
}

int main(void) {
  run_test("tick_counter_decrements_and_saturates",
           test_tick_counter_decrements_and_saturates);
  run_test("inactive_flags_clear_mode_and_delta",
           test_inactive_flags_clear_mode_and_delta);
  run_test("either_active_flag_enables_camera_update",
           test_either_active_flag_enables_camera_update);
  run_test("zero_camera_clears_mode_and_delta",
           test_zero_camera_clears_mode_and_delta);
  run_test("high_bound_0xFFE80000_is_allowed",
           test_high_bound_0xFFE80000_is_allowed);
  run_test("high_bounds_0xFFE80001_and_max_clear_delta_only",
           test_high_bounds_0xFFE80001_and_max_clear_delta_only);
  run_test("odd_even_camera_updates_and_wrap",
           test_odd_even_camera_updates_and_wrap);
  run_test("countdown_30_to_zero_clears_delta_on_call_31",
           test_countdown_30_to_zero_clears_delta_on_call_31);
  run_test("zero_countdown_delta_8_is_preserved",
           test_zero_countdown_delta_8_is_preserved);
  run_test("zero_countdown_delta_9_and_above_are_cleared",
           test_zero_countdown_delta_9_and_above_are_cleared);

  printf("%d test(s), %d failed\n", g_tests_run, g_tests_failed);
  return g_tests_failed == 0 ? 0 : 1;
}
