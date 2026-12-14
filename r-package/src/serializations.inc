// -*- C -*-
static bool serialize(uint8_t *buf, int need, randompack_rng *rng) {
  (void)need;
  rng_blob blob = {0};
  blob.version = RNG_STATE_VERSION;
  blob.engine  = rng->engine;

  // Copy core 64-bit state
  memcpy(blob.state_u64, &rng->state, sizeof(blob.state_u64));
  blob.buf_word   = rng->buf_word;
  blob.buf_byte   = rng->buf_byte;
  if (rng->bitexact) blob.options |= RNG_STATE_BITEXACT;
  if (rng->usefullmantissa) blob.options |= RNG_STATE_FULL_MANTISSA;
  memcpy(blob.buf, rng->buf.u64, sizeof blob.buf);
  memcpy(buf, &blob, STATE_NEED);
  return true;
}

static bool deserialize(rng_blob *blob, rng_entry *ent, randompack_rng *rng) {
  rng->engine = blob->engine;
  rng->fill = ent->fill;
  memcpy(&rng->state, blob->state_u64, sizeof(blob->state_u64));
  copy64(rng->buf.u64, blob->buf, BUFSIZE);
  rng->buf_word = blob->buf_word;
  rng->buf_byte = blob->buf_byte;
  if (blob->version == RNG_STATE_VERSION) {
    rng->bitexact = (blob->options & RNG_STATE_BITEXACT) != 0;
    rng->usefullmantissa = (blob->options & RNG_STATE_FULL_MANTISSA) != 0;
  }
  return true;
}
