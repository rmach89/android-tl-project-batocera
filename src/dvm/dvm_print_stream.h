/*
 * Copyright © 2026 Yuichiro Nakada / Project Lunaria
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

/* java.io.PrintStream and the console stream behind System.out/err.
 *
 * Reconstructed: upstream references this header but never committed it.
 * PrintStream is a FilterOutputStream: text is encoded as UTF-8 and written
 * to the wrapped stream ("out", declared by FilterOutputStream).  System.out
 * and System.err wrap a lunaria.ConsoleOutputStream that writes to the
 * host's stderr, where the rest of the VM's log already goes. */

/* Defined later in this unity build, with PrintWriter. */
static char *pw_text_of(struct dvm *vm, const union dvm_value *args, int nargs,
                        const char *sig);

static const char *const rt_printstream_ifaces[] = {
  "Ljava/lang/Appendable;", "Ljava/io/Closeable;", "Ljava/io/Flushable;", NULL
};
static const struct rt_field rt_printstream_fields[] = {
  { "autoFlush", "Z" }, { "error", "Z" }, F_END
};

static bool ps_call_out(struct dvm *vm, dvm_ref self, const char *name,
                        const char *sig, const union dvm_value *a, int n)
{
  union dvm_value o = { 0 }, ign = { 0 };
  (void)dvm_get_field(vm, self, "out", "Ljava/io/OutputStream;", &o);
  if (!o.l) {
    rt_set_int(vm, self, "error", 1);
    return true;
  }
  struct dvm_class *oc = dvm_object_class(vm, o.l);
  struct dvm_method *m = oc ? dvm_find_method(vm, oc, name, sig) : NULL;
  if (!m || !dvm_call(vm, m, o.l, a, n, &ign)) {
    /* PrintStream never throws IOException; it remembers it. */
    dvm_clear_exception(vm);
    rt_set_int(vm, self, "error", 1);
  }
  return true;
}

static bool ps_emit(struct dvm *vm, dvm_ref self, const char *text, size_t len)
{
  if (!len) return true;
  dvm_ref arr = dvm_new_array(vm, 'B', "B", (uint32_t)len);
  if (!arr) return true;
  memcpy(dvm_array_data(vm, arr), text, len);
  union dvm_value a[3] = { { .l = arr }, { .i = 0 }, { .i = (int32_t)len } };
  return ps_call_out(vm, self, "write", "([BII)V", a, 3);
}

static bool ps_init(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                    int nargs, union dvm_value *out)
{
  (void)out;
  const char *sig = builtin_sig();
  if (sig && !strncmp(sig, "(Ljava/io/OutputStream;", 23)) {
    union dvm_value v = { .l = ARG(0).l };
    (void)dvm_set_field(vm, self, "out", "Ljava/io/OutputStream;", v);
    rt_set_int(vm, self, "autoFlush", nargs >= 2 ? ARG(1).i : 0);
    RETV();
  }
  /* PrintStream(String | File [, charset]): a FileOutputStream underneath. */
  struct dvm_class *fc = dvm__class_by_desc(vm, "Ljava/io/FileOutputStream;");
  dvm_ref f = fc ? dvm_new_object(vm, fc) : 0;
  const char *fsig = sig && !strncmp(sig, "(Ljava/io/File;", 15)
                     ? "(Ljava/io/File;)V" : "(Ljava/lang/String;)V";
  struct dvm_method *ctor = fc ? dvm_find_method(vm, fc, "<init>", fsig) : NULL;
  union dvm_value a = { .l = ARG(0).l }, ign = { 0 };
  if (!f || !ctor || !dvm_call(vm, ctor, f, &a, 1, &ign)) return !dvm_exception(vm) && f;
  union dvm_value v = { .l = f };
  (void)dvm_set_field(vm, self, "out", "Ljava/io/OutputStream;", v);
  RETV();
}

static bool ps_flush(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                     int nargs, union dvm_value *out)
{
  (void)args;
  (void)nargs;
  (void)out;
  return ps_call_out(vm, self, "flush", "()V", NULL, 0);
}

static bool ps_close(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                     int nargs, union dvm_value *out)
{
  (void)args;
  (void)nargs;
  (void)out;
  return ps_call_out(vm, self, "close", "()V", NULL, 0);
}

static bool ps_print(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                     int nargs, union dvm_value *out)
{
  const char *n = builtin_name();
  char *text = pw_text_of(vm, args, nargs, builtin_sig());
  if (!text) return false;                      /* toString() threw */
  const bool ln = n && !strcmp(n, "println");
  (void)ps_emit(vm, self, text, strlen(text));
  free(text);
  if (ln) (void)ps_emit(vm, self, "\n", 1);
  if (ln && rt_get_int(vm, self, "autoFlush"))
    (void)ps_call_out(vm, self, "flush", "()V", NULL, 0);
  if (n && !strcmp(n, "append")) RETL(self);
  RETV();
}

/* write(int) / write(byte[]) / write(byte[], off, len): raw bytes. */
static bool ps_write(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                     int nargs, union dvm_value *out)
{
  (void)out;
  const char *sig = builtin_sig();
  if (sig && sig[1] == 'I') {
    union dvm_value a = { .i = ARG(0).i };
    (void)ps_call_out(vm, self, "write", "(I)V", &a, 1);
  } else if (nargs >= 3) {
    union dvm_value a[3] = { ARG(0), ARG(1), ARG(2) };
    (void)ps_call_out(vm, self, "write", "([BII)V", a, 3);
  } else if (ARG(0).l) {
    union dvm_value a[3] = { ARG(0), { .i = 0 },
      { .i = (int32_t)dvm_array_length(vm, ARG(0).l) }
    };
    (void)ps_call_out(vm, self, "write", "([BII)V", a, 3);
  }
  if (rt_get_int(vm, self, "autoFlush"))
    (void)ps_call_out(vm, self, "flush", "()V", NULL, 0);
  RETV();
}

static bool ps_format(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                      int nargs, union dvm_value *out)
{
  union dvm_value r = { 0 };
  /* format(Locale, String, Object[]) drops the locale. */
  const char *sig = builtin_sig();
  int skip = sig && !strncmp(sig, "(Ljava/util/Locale;", 19) ? 1 : 0;
  if (!s_format(vm, 0, args + skip, nargs - skip, &r)) return false;
  const char *s = r.l ? dvm_string_utf8(vm, r.l) : NULL;
  if (s) (void)ps_emit(vm, self, s, strlen(s));
  RETL(self);
}

static bool ps_checkError(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                          int nargs, union dvm_value *out)
{
  (void)args;
  (void)nargs;
  (void)ps_call_out(vm, self, "flush", "()V", NULL, 0);
  RETI(rt_get_int(vm, self, "error") ? 1 : 0);
}

#define PS_BOTH(sig) M("print", "(" sig ")V", ps_print), M("println", "(" sig ")V", ps_print)
static const struct rt_method rt_printstream[] = {
  M("<init>", "(Ljava/io/OutputStream;)V", ps_init),
  M("<init>", "(Ljava/io/OutputStream;Z)V", ps_init),
  M("<init>", "(Ljava/io/OutputStream;ZLjava/lang/String;)V", ps_init),
  M("<init>", "(Ljava/lang/String;)V", ps_init),
  M("<init>", "(Ljava/lang/String;Ljava/lang/String;)V", ps_init),
  M("<init>", "(Ljava/io/File;)V", ps_init),
  M("<init>", "(Ljava/io/File;Ljava/lang/String;)V", ps_init),
  M("println", "()V", ps_print),
  PS_BOTH("Ljava/lang/String;"), PS_BOTH("Ljava/lang/Object;"),
  PS_BOTH("Z"), PS_BOTH("C"), PS_BOTH("I"), PS_BOTH("J"),
  PS_BOTH("F"), PS_BOTH("D"), PS_BOTH("[C"),
  M("append", "(Ljava/lang/CharSequence;)Ljava/io/PrintStream;", ps_print),
  M("append", "(C)Ljava/io/PrintStream;", ps_print),
  M("write", "(I)V", ps_write),
  M("write", "([B)V", ps_write),
  M("write", "([BII)V", ps_write),
  M("printf", "(Ljava/lang/String;[Ljava/lang/Object;)Ljava/io/PrintStream;", ps_format),
  M("printf", "(Ljava/util/Locale;Ljava/lang/String;[Ljava/lang/Object;)Ljava/io/PrintStream;", ps_format),
  M("format", "(Ljava/lang/String;[Ljava/lang/Object;)Ljava/io/PrintStream;", ps_format),
  M("format", "(Ljava/util/Locale;Ljava/lang/String;[Ljava/lang/Object;)Ljava/io/PrintStream;", ps_format),
  M("flush", "()V", ps_flush),
  M("close", "()V", ps_close),
  M("checkError", "()Z", ps_checkError),
  M_END,
};
#undef PS_BOTH

/* lunaria.ConsoleOutputStream: bytes straight to the host's stderr, line by
 * line with a tag so app output can be told apart from the VM's own log. */
static const struct rt_field rt_console_fields[] = { { "err", "Z" }, F_END };

static bool console_write(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                          int nargs, union dvm_value *out)
{
  (void)out;
  const char *sig = builtin_sig();
  FILE *to = stderr;
  (void)self;
  if (sig && sig[1] == 'I') {
    fputc(ARG(0).i & 0xff, to);
    RETV();
  }
  if (!ARG(0).l) {
    dvm__throw(vm, "java/lang/NullPointerException", "b");
    return false;
  }
  const uint8_t *p = dvm_array_data(vm, ARG(0).l);
  int32_t len = (int32_t)dvm_array_length(vm, ARG(0).l);
  int32_t off = nargs >= 3 ? ARG(1).i : 0;
  int32_t n = nargs >= 3 ? ARG(2).i : len;
  if (off < 0 || n < 0 || off > len - n) {
    dvm__throw(vm, "java/lang/IndexOutOfBoundsException", "write");
    return false;
  }
  if (p && n) fwrite(p + off, 1, (size_t)n, to);
  RETV();
}

static bool console_flush(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                          int nargs, union dvm_value *out)
{
  (void)vm;
  (void)self;
  (void)args;
  (void)nargs;
  (void)out;
  fflush(stderr);
  RETV();
}

static const struct rt_method rt_console[] = {
  M("write", "(I)V", console_write),
  M("write", "([B)V", console_write),
  M("write", "([BII)V", console_write),
  M("flush", "()V", console_flush),
  M("close", "()V", console_flush),
  M_END,
};

/* System.out / System.err: an autoflushing PrintStream over the console. */
static bool ps_init_console(struct dvm *vm, dvm_ref ps, bool err)
{
  struct dvm_class *cc = dvm__class_by_desc(vm, "Llunaria/ConsoleOutputStream;");
  dvm_ref con = cc ? dvm_new_object(vm, cc) : 0;
  if (!con) return false;
  dvm_pin(vm, con);
  rt_set_int(vm, con, "err", err ? 1 : 0);
  union dvm_value v = { .l = con };
  (void)dvm_set_field(vm, ps, "out", "Ljava/io/OutputStream;", v);
  rt_set_int(vm, ps, "autoFlush", 1);
  return true;
}
