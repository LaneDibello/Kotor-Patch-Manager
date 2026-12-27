#include "playlist_gate.h"

void k1_worker_begin(K1PlaylistGate *gate, uintptr_t owner)
{
    if (owner != 0)
        atomic_store_explicit(&gate->busy_owner, owner, memory_order_release);
}

void k1_worker_end(K1PlaylistGate *gate, uintptr_t owner)
{
    if (owner != 0) {
        uintptr_t expected = owner;
        (void)atomic_compare_exchange_strong_explicit(
            &gate->busy_owner, &expected, 0,
            memory_order_release, memory_order_relaxed);
    }
}

uint32_t k1_modal_wait_value(const K1PlaylistGate *gate, uintptr_t owner,
                             uint32_t native_value, uint32_t stop_requested)
{
    /* Preserve the native predicate for normal playback, shutdown, unknown
       state values and null owners. Only bridge a zero-activity gap for the
       same worker while it is still processing the wake cycle. */
    if (native_value != 0 || stop_requested != 0 || owner == 0)
        return native_value;
    return atomic_load_explicit(&gate->busy_owner, memory_order_acquire) == owner;
}
