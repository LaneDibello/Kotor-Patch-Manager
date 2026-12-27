#ifndef K1_PLAYLIST_GATE_H
#define K1_PLAYLIST_GATE_H
#include <stdint.h>
#include <stdatomic.h>

/* The single native movie worker's owner identity; not an engine pointer to
 * dereference here. The owner is live only between the worker's wake and its
 * terminal publication. No new ownership of game objects is introduced. */
typedef struct {
    atomic_uintptr_t busy_owner;
} K1PlaylistGate;

#define K1_PLAYLIST_GATE_INIT { 0 }

void k1_worker_begin(K1PlaylistGate *gate, uintptr_t owner);
void k1_worker_end(K1PlaylistGate *gate, uintptr_t owner);
/* Native value must be sampled first, by the existing modal caller. Nonzero
 * stop_requested preserves the original modal shutdown behavior. Other
 * queries of individual-movie activity must remain untouched. */
uint32_t k1_modal_wait_value(const K1PlaylistGate *gate, uintptr_t owner,
                             uint32_t native_value, uint32_t stop_requested);
#endif
