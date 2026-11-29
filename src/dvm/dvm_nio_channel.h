/*
 * Copyright © 2026 Yuichiro Nakada / Project Lunaria
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

/* java.nio.channels.Channel, InterruptibleChannel,
 * spi.AbstractInterruptibleChannel and SelectableChannel.
 *
 * Reconstructed: upstream references this header but never committed it.
 * The interfaces only declare their contract.  AbstractInterruptibleChannel
 * keeps the JDK's close-once rule: the first close() calls the subclass's
 * implCloseChannel(), later ones do nothing. */

#define NIO_ABSTRACT(n, s) { n, s, NULL, DEX_ACC_PUBLIC | DEX_ACC_ABSTRACT }

static const struct rt_method rt_channel_contract[] = {
  NIO_ABSTRACT("isOpen", "()Z"),
  NIO_ABSTRACT("close", "()V"),
  M_END,
};
static const char *const rt_channel_ifaces[] = { "Ljava/io/Closeable;", NULL };
static const char *const rt_interruptible_ifaces[] = {
  "Ljava/nio/channels/Channel;", NULL
};
static const char *const rt_interruptible_base_ifaces[] = {
  "Ljava/nio/channels/InterruptibleChannel;", "Ljava/nio/channels/Channel;",
  "Ljava/io/Closeable;", NULL
};
static const struct rt_field rt_interruptible_channel_fields[] = {
  { "closed", "Z" }, F_END
};

static bool aic_isOpen(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                       int nargs, union dvm_value *out)
{
  (void)args;
  (void)nargs;
  RETI(rt_get_int(vm, self, "closed") ? 0 : 1);
}

static bool aic_close(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                      int nargs, union dvm_value *out)
{
  (void)args;
  (void)nargs;
  (void)out;
  if (rt_get_int(vm, self, "closed")) RETV();
  rt_set_int(vm, self, "closed", 1);
  struct dvm_class *c = dvm_object_class(vm, self);
  struct dvm_method *m = c ? dvm_find_method(vm, c, "implCloseChannel", "()V") : NULL;
  if (m && (m->has_code || m->builtin)) {
    union dvm_value ign = { 0 };
    if (!dvm_call(vm, m, self, NULL, 0, &ign)) return false;
  }
  RETV();
}

static const struct rt_method rt_interruptible_channel[] = {
  M("<init>", "()V", nop_void),
  M("isOpen", "()Z", aic_isOpen),
  M("close", "()V", aic_close),
  NIO_ABSTRACT("implCloseChannel", "()V"),
  M_END,
};

/* Blocking mode is the only mode: there is no Selector to register with. */
static bool sc_isBlocking(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                          int nargs, union dvm_value *out)
{
  (void)vm;
  (void)self;
  (void)args;
  (void)nargs;
  RETI(1);
}
static bool sc_configureBlocking(struct dvm *vm, dvm_ref self,
                                 const union dvm_value *args, int nargs,
                                 union dvm_value *out)
{
  (void)nargs;
  if (!ARG(0).i) {
    dvm__throw(vm, "java/lang/UnsupportedOperationException", "non-blocking channels");
    return false;
  }
  RETL(self);
}
static bool sc_isRegistered(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                            int nargs, union dvm_value *out)
{
  (void)vm;
  (void)self;
  (void)args;
  (void)nargs;
  RETI(0);
}

static const struct rt_method rt_selectable_channel[] = {
  M("<init>", "()V", nop_void),
  M("isBlocking", "()Z", sc_isBlocking),
  M("configureBlocking", "(Z)Ljava/nio/channels/SelectableChannel;", sc_configureBlocking),
  M("isRegistered", "()Z", sc_isRegistered),
  M_END,
};

#undef NIO_ABSTRACT
