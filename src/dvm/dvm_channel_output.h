/*
 * Copyright © 2026 Yuichiro Nakada / Project Lunaria
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

/* Channels.newOutputStream(WritableByteChannel): the anonymous Channels$1
 * OutputStream that writes through to the channel.
 *
 * Reconstructed: upstream references this header but never committed it.
 * Each write wraps the bytes in a ByteBuffer and calls the channel's
 * write(ByteBuffer) until the buffer is drained, as the JDK adapter does. */

static const struct rt_field rt_channel_output_fields[] = {
  { "ch", "Ljava/nio/channels/WritableByteChannel;" }, F_END
};

static bool chout_channel(struct dvm *vm, dvm_ref self, dvm_ref *ch)
{
  union dvm_value v = { 0 };
  (void)dvm_get_field(vm, self, "ch", "Ljava/nio/channels/WritableByteChannel;", &v);
  *ch = v.l;
  if (!v.l) {
    dvm__throw(vm, "java/nio/channels/ClosedChannelException", "stream closed");
    return false;
  }
  return true;
}

static bool chout_push(struct dvm *vm, dvm_ref ch, dvm_ref bytes, int32_t off, int32_t n)
{
  struct dvm_class *bc = dvm__class_by_desc(vm, "Ljava/nio/ByteBuffer;");
  struct dvm_method *wrap = bc ? dvm_find_method(vm, bc, "wrap", "([BII)Ljava/nio/ByteBuffer;") : NULL;
  union dvm_value a[3] = { { .l = bytes }, { .i = off }, { .i = n } }, buf = { 0 };
  if (!wrap || !dvm_call(vm, wrap, 0, a, 3, &buf) || !buf.l) return !dvm_exception(vm);
  struct dvm_class *cc = dvm_object_class(vm, ch);
  struct dvm_method *w = cc ? dvm_find_method(vm, cc, "write", "(Ljava/nio/ByteBuffer;)I") : NULL;
  struct dvm_class *bk = dvm_object_class(vm, buf.l);
  struct dvm_method *rem = bk ? dvm_find_method(vm, bk, "remaining", "()I") : NULL;
  if (!w || !rem) return true;
  for (int spins = 0; spins < 1 << 16; ++spins) {
    union dvm_value left = { 0 }, wrote = { 0 };
    if (!dvm_call(vm, rem, buf.l, NULL, 0, &left)) return false;
    if (left.i <= 0) break;
    if (!dvm_call(vm, w, ch, &buf, 1, &wrote)) return false;
  }
  return true;
}

static bool chout_write(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                        int nargs, union dvm_value *out)
{
  (void)out;
  dvm_ref ch = 0;
  if (!chout_channel(vm, self, &ch)) return false;
  const char *sig = builtin_sig();
  if (sig && sig[1] == 'I') {
    dvm_ref one = dvm_new_array(vm, 'B', "B", 1);
    if (!one) RETV();
    ((uint8_t *)dvm_array_data(vm, one))[0] = (uint8_t)ARG(0).i;
    if (!chout_push(vm, ch, one, 0, 1)) return false;
    RETV();
  }
  if (!ARG(0).l) {
    dvm__throw(vm, "java/lang/NullPointerException", "b");
    return false;
  }
  int32_t len = (int32_t)dvm_array_length(vm, ARG(0).l);
  int32_t off = nargs >= 3 ? ARG(1).i : 0, n = nargs >= 3 ? ARG(2).i : len;
  if (off < 0 || n < 0 || off > len - n) {
    dvm__throw(vm, "java/lang/IndexOutOfBoundsException", "write");
    return false;
  }
  if (n && !chout_push(vm, ch, ARG(0).l, off, n)) return false;
  RETV();
}

static bool chout_close(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                        int nargs, union dvm_value *out)
{
  (void)args;
  (void)nargs;
  (void)out;
  union dvm_value v = { 0 };
  (void)dvm_get_field(vm, self, "ch", "Ljava/nio/channels/WritableByteChannel;", &v);
  if (!v.l) RETV();
  struct dvm_class *cc = dvm_object_class(vm, v.l);
  struct dvm_method *m = cc ? dvm_find_method(vm, cc, "close", "()V") : NULL;
  union dvm_value ign = { 0 };
  if (m && !dvm_call(vm, m, v.l, NULL, 0, &ign)) return false;
  RETV();
}

static const struct rt_method rt_channel_output[] = {
  M("write", "(I)V", chout_write),
  M("write", "([B)V", chout_write),
  M("write", "([BII)V", chout_write),
  M("flush", "()V", nop_void),
  M("close", "()V", chout_close),
  M_END,
};

static bool channels_new_output(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                                int nargs, union dvm_value *out)
{
  (void)self;
  (void)nargs;
  if (!ARG(0).l) {
    dvm__throw(vm, "java/lang/NullPointerException", "ch");
    return false;
  }
  struct dvm_class *c = dvm__class_by_desc(vm, "Ljava/nio/channels/Channels$1;");
  dvm_ref s = c ? dvm_new_object(vm, c) : 0;
  if (!s) RETL(0);
  union dvm_value v = { .l = ARG(0).l };
  (void)dvm_set_field(vm, s, "ch", "Ljava/nio/channels/WritableByteChannel;", v);
  RETL(s);
}
