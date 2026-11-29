/*
 * Copyright © 2026 Yuichiro Nakada / Project Lunaria
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

/* java.util.concurrent.ArrayBlockingQueue.
 *
 * Reconstructed: upstream references this header but never committed it.
 * Storage is the same list the other concurrent queues use (see
 * rt_linked_transfer_queue), with the fixed capacity the JDK class promises:
 * offer() refuses and add() throws once the queue is full.  put() on a full
 * queue appends instead of parking, because this VM's executors run tasks
 * themselves and a producer parked under the GIL would never be woken. */

static const struct rt_field rt_abq_fields[] = {
  { "capacity", "I" }, { "fair", "Z" }, F_END
};

static int32_t abq_count(struct dvm *vm, dvm_ref self)
{
  union dvm_value r = { 0 };
  (void)list_size(vm, self, NULL, 0, &r);
  return r.i;
}

static bool abq_init(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                     int nargs, union dvm_value *out)
{
  if (nargs < 1 || ARG(0).i <= 0) {
    dvm__throw(vm, "java/lang/IllegalArgumentException", "capacity");
    return false;
  }
  if (!list_init(vm, self, NULL, 0, out)) return false;
  rt_set_int(vm, self, "capacity", ARG(0).i);
  rt_set_int(vm, self, "fair", nargs >= 2 ? ARG(1).i : 0);
  if (nargs >= 3 && ARG(2).l) {
    /* (int, boolean, Collection): copy it in, refusing more than fits. */
    union dvm_value one = { .l = ARG(2).l };
    union dvm_value ign = { 0 };
    struct dvm_class *cc = dvm_object_class(vm, one.l);
    struct dvm_method *it = cc ? dvm_find_method(vm, cc, "iterator", "()Ljava/util/Iterator;") : NULL;
    union dvm_value iter = { 0 };
    if (!it || !dvm_call(vm, it, one.l, NULL, 0, &iter) || !iter.l) return !dvm_exception(vm);
    struct dvm_class *ic = dvm_object_class(vm, iter.l);
    struct dvm_method *has = ic ? dvm_find_method(vm, ic, "hasNext", "()Z") : NULL;
    struct dvm_method *next = ic ? dvm_find_method(vm, ic, "next", "()Ljava/lang/Object;") : NULL;
    if (!has || !next) RETV();
    for (;;) {
      union dvm_value h = { 0 }, e = { 0 };
      if (!dvm_call(vm, has, iter.l, NULL, 0, &h)) return false;
      if (!h.i) break;
      if (!dvm_call(vm, next, iter.l, NULL, 0, &e)) return false;
      if (abq_count(vm, self) >= ARG(0).i) {
        dvm__throw(vm, "java/lang/IllegalArgumentException", "collection larger than capacity");
        return false;
      }
      if (!ltq_offer(vm, self, &e, 1, &ign)) return false;
    }
  }
  RETV();
}

/* add / offer / offer(e, timeout, unit) / put share one entry point and are
 * told apart by name and signature, as the JDK's contract differs per call. */
static bool abq_offer(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                      int nargs, union dvm_value *out)
{
  if (!nargs || !ARG(0).l) {
    dvm__throw(vm, "java/lang/NullPointerException", "e");
    return false;
  }
  const char *n = builtin_name();
  int32_t cap = rt_get_int(vm, self, "capacity");
  if (cap > 0 && abq_count(vm, self) >= cap && n && strcmp(n, "put")) {
    if (!strcmp(n, "add")) {
      dvm__throw(vm, "java/lang/IllegalStateException", "Queue full");
      return false;
    }
    RETI(0);
  }
  if (!ltq_offer(vm, self, args, 1, out)) return false;
  if (n && !strcmp(n, "put")) RETV();
  RETI(1);
}

static bool abq_remaining(struct dvm *vm, dvm_ref self, const union dvm_value *args,
                          int nargs, union dvm_value *out)
{
  (void)args;
  (void)nargs;
  int32_t left = rt_get_int(vm, self, "capacity") - abq_count(vm, self);
  RETI(left > 0 ? left : 0);
}

static const struct rt_method rt_abq[] = {
  M("<init>", "(I)V", abq_init),
  M("<init>", "(IZ)V", abq_init),
  M("<init>", "(IZLjava/util/Collection;)V", abq_init),
  M("add", "(Ljava/lang/Object;)Z", abq_offer),
  M("offer", "(Ljava/lang/Object;)Z", abq_offer),
  M("offer", "(Ljava/lang/Object;JLjava/util/concurrent/TimeUnit;)Z", abq_offer),
  M("put", "(Ljava/lang/Object;)V", abq_offer),
  M("take", "()Ljava/lang/Object;", ltq_take),
  M("poll", "()Ljava/lang/Object;", list_poll_first),
  M("poll", "(JLjava/util/concurrent/TimeUnit;)Ljava/lang/Object;", q_poll_timed),
  M("peek", "()Ljava/lang/Object;", q_peek),
  M("element", "()Ljava/lang/Object;", list_peek_first),
  M("remove", "()Ljava/lang/Object;", deque_end),
  M("remove", "(Ljava/lang/Object;)Z", list_remove_obj),
  M("size", "()I", list_size),
  M("isEmpty", "()Z", list_isEmpty),
  M("clear", "()V", list_clear),
  M("contains", "(Ljava/lang/Object;)Z", list_contains),
  M("remainingCapacity", "()I", abq_remaining),
  M("drainTo", "(Ljava/util/Collection;)I", q_drainTo),
  M("drainTo", "(Ljava/util/Collection;I)I", q_drainTo),
  M("iterator", "()Ljava/util/Iterator;", list_iterator),
  M_END,
};

/* iterator() hands out the shared list iterator, so ArrayBlockingQueue$Itr
 * only has to exist for code that names the class. */
static const struct rt_field rt_abq_iter_fields[] = { F_END };
static const struct rt_method rt_abq_iter[] = { M_END };
