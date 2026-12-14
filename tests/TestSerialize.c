// -*- C -*-
// Tests for randompack_serialize / randompack_deserialize.
//   (yes I'll admit it, it's created with ChatGPT)
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "randompack.h"
#include "randompack_config.h"
#include "randompack_internal.h"
#include "test_util.h"
#include "xCheck.h"

static int state_need_test(void) {
  return 2*sizeof(uint32_t)
    + sizeof(randompack_state)
    + 4*sizeof(uint32_t)
    + sizeof(((randompack_rng *)0)->buf);
}

// --- helpers -------------------------------------------------------------
static engine_table_entry *find_engine_meta(const char *name) {
  for (int i=0; i<LEN(engine_table); i++)
    if (!strcmp(engine_table[i].name, name))
      return &engine_table[i];
  return 0;
}

static bool pcg_supported(void) {
  randompack_rng *rng = randompack_create("pcg64");
  if (!rng) return false;
  char *err = randompack_last_error(rng);
  bool ok = (!err || !err[0]);
  randompack_free(rng);
  return ok;
}

static void make_state(uint64_t *s, int n, rng_engine e) {
  for (int i=0; i<n; i++)
    s[i] = i + 1;
  // PCG increment must be odd
  if (e == PCG64)
    s[2] |= 1ULL;
}

static uint8_t *serialize_rng(randompack_rng *rng, int *len) {
  bool ok = randompack_serialize(0, len, rng);
  check_success(ok, rng);
  uint8_t *buf = 0;
  TEST_ALLOC(buf, *len);
  ok = randompack_serialize(buf, len, rng);
  check_success(ok, rng);
  return buf;
}

static bool equal_vecd_bits(double *a, double *b, int n) {
  uint64_t ua[32], ub[32];
  xCheck(n <= LEN(ua));
  memcpy(ua, a, n*sizeof(double));
  memcpy(ub, b, n*sizeof(double));
  return memcmp(ua, ub, n*sizeof(uint64_t)) == 0;
}

static void draw_mix(randompack_rng *rng,
                     uint32_t *u32, int nu32,
                     double *z, int nz,
                     uint64_t *u64, int nu64) {
  bool ok = randompack_uint32(u32, nu32, 0, rng);
  check_success(ok, rng);
  ok = randompack_norm(z, nz, rng);
  check_success(ok, rng);
  ok = randompack_uint64(u64, nu64, 0, rng);
  check_success(ok, rng);
}
// --- tests ---------------------------------------------------------------
static void test_engine_mismatch_rejected(void) {
  randompack_rng *r1 = randompack_create("chacha20");
  randompack_rng *r2 = randompack_create("x256++");
  ASSERT(r1 && r2);
  engine_table_entry *m = find_engine_meta("chacha20");
  uint64_t state[8];
  make_state(state, m->state_words, r1->engine);
  bool ok = randompack_set_state(state, m->state_words, r1);
  check_success(ok, r1);
  int len = 0;
  uint8_t *buf = serialize_rng(r1, &len);
  ok = randompack_deserialize(buf, len, r2);
  check_failure(ok, r2);
  FREE(buf);
  randompack_free(r1);
  randompack_free(r2);
}

static void test_corrupt_header_rejected(void) {
  randompack_rng *rng = randompack_create("x256++");
  ASSERT(rng);
  engine_table_entry *m = find_engine_meta("x256++");
  uint64_t state[8];
  make_state(state, m->state_words, rng->engine);
  bool ok = randompack_set_state(state, m->state_words, rng);
  check_success(ok, rng);
  int len = 0;
  uint8_t *buf = serialize_rng(rng, &len);
  uint32_t *hdr = (uint32_t *)buf;
  hdr[0] = 99;           // bad version
  ok = randompack_deserialize(buf, len, rng);
  check_failure(ok, rng);
  hdr[0] = 1;
  hdr[1] = 99;           // bad engine
  ok = randompack_deserialize(buf, len, rng);
  check_failure(ok, rng);
  FREE(buf);
  randompack_free(rng);
}

static void test_serialize_roundtrip_and_truncation(void) {
  bool pcg_ok = pcg_supported();
  int n = 0;
  char **engines = get_engines(&n);
  for (int i=0; i<n; i++) {
    if (!pcg_ok && !strcmp(engines[i], "pcg64")) continue;
    engine_table_entry *m = find_engine_meta(engines[i]);
    xCheck(m != 0);
    randompack_rng *r1 = randompack_create(engines[i]);
    randompack_rng *r2 = randompack_create(engines[i]);
    ASSERT(r1 && r2);
    uint64_t state[16];
    make_state(state, m->state_words, r1->engine);
    bool ok = randompack_set_state(state, m->state_words, r1);
    check_success(ok, r1);
    int need = 0;
    ok = randompack_serialize(0, &need, r1);
    check_success(ok, r1);
    xCheck(need == state_need_test());
    uint8_t *buf = serialize_rng(r1, &need);
    uint32_t u32a[23], u32b[23];
    double   za[11],  zb[11];
    uint64_t u64a[17], u64b[17];
    draw_mix(r1, u32a, 23, za, 11, u64a, 17);
    ok = randompack_deserialize(buf, need, r2);
    check_success(ok, r2);
    draw_mix(r2, u32b, 23, zb, 11, u64b, 17);
    CHECK_EQUALV(u32a, u32b, 23);
    xCheck(equal_vecd_bits(za, zb, 11));
    CHECK_EQUALV(u64a, u64b, 17);
    FREE(buf);
    randompack_free(r1);
    randompack_free(r2);
  }
  free_engines(engines, n);
}

static void test_buffer_serialized(void) {
  uint32_t a[4], b[4];
  randompack_rng *r1 = create_seeded_rng("x256++", 5);
  randompack_rng *r2 = randompack_create("x256++");
  randompack_rng *r3 = create_seeded_rng("x256++", 5);
  xCheck(r1 && r2 && r3);
  bool ok = randompack_uint32(a, 2, 0, r1);
  check_success(ok, r1);
  int len = 0;
  uint8_t *buf = serialize_rng(r1, &len);
  ok = randompack_deserialize(buf, len, r2);
  check_success(ok, r2);
  ok = randompack_uint32(a + 2, 2, 0, r2);
  check_success(ok, r2);
  ok = randompack_uint32(b, 4, 0, r3);
  check_success(ok, r3);
  CHECK_EQUALV(a, b, 4);
  FREE(buf);
  randompack_free(r1);
  randompack_free(r2);
  randompack_free(r3);
}

static void test_serialized_sampling_options(void) {
  randompack_rng *source = create_seeded_rng("x256++", 123);
  randompack_rng *restored = create_seeded_rng("x256++", 456);
  for (int k = 0; k < 4; k++) {
    bool bitexact = k & 1, full_mantissa = k & 2;
    check_success(randompack_bitexact(source, bitexact), source);
    check_success(randompack_full_mantissa(source, full_mantissa), source);
    check_success(randompack_bitexact(restored, !bitexact), restored);
    check_success(randompack_full_mantissa(restored, !full_mantissa), restored);
    int len = 0;
    uint8_t *buf = serialize_rng(source, &len);
    check_success(randompack_deserialize(buf, len, restored), restored);
    xCheck(restored->bitexact == bitexact);
    xCheck(restored->usefullmantissa == full_mantissa);
    double a[16], b[16];
    check_success(randompack_u01(a, LEN(a), source), source);
    check_success(randompack_u01(b, LEN(b), restored), restored);
    xCheck(equal_vecd_bits(a, b, LEN(a)));
    check_success(randompack_lognormal(a, LEN(a), 1.25, 2.5, source), source);
    check_success(randompack_lognormal(b, LEN(b), 1.25, 2.5, restored), restored);
    xCheck(equal_vecd_bits(a, b, LEN(a)));
    FREE(buf);
  }
  randompack_free(source);
  randompack_free(restored);
}

static void test_legacy_state(void) {
  randompack_rng *source = create_seeded_rng("x256++", 123);
  randompack_rng *restored = create_seeded_rng("x256++", 456);
  int len = 0;
  uint8_t *buf = serialize_rng(source, &len);
  uint32_t version = 1;
  memcpy(buf, &version, sizeof(version));
  // Version 1 stored zeros in both reserved words before the raw buffer.
  memset(buf + len - sizeof(source->buf) - 2*sizeof(uint32_t), 0, 2*sizeof(uint32_t));
  check_success(randompack_bitexact(restored, true), restored);
  check_success(randompack_full_mantissa(restored, true), restored);
  check_success(randompack_deserialize(buf, len, restored), restored);
  xCheck(restored->bitexact);
  xCheck(restored->usefullmantissa);
  uint32_t a[4], b[4];
  check_success(randompack_uint32(a, LEN(a), 0, source), source);
  check_success(randompack_uint32(b, LEN(b), 0, restored), restored);
  CHECK_EQUALV(a, b, LEN(a));
  FREE(buf);
  randompack_free(source);
  randompack_free(restored);
}
// --- entry point ---------------------------------------------------------
void TestSerialize(void) {
  test_engine_mismatch_rejected();
  test_corrupt_header_rejected();
  test_serialize_roundtrip_and_truncation();
  test_buffer_serialized();
  test_serialized_sampling_options();
  test_legacy_state();
}
