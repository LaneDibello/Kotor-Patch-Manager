/* KOTOR I playlist synchronization: release adapter, without diagnostic I/O.
 * The four callback signatures and five KPM definitions are unchanged from
 * the gameplay-accepted v0.3 diagnostic build. */
#include "playlist_gate.h"

static K1PlaylistGate gate = K1_PLAYLIST_GATE_INIT;

void K1MovieCycleBegin(uintptr_t owner) { k1_worker_begin(&gate, owner); }
void K1MovieCycleEnd(uintptr_t owner) { k1_worker_end(&gate, owner); }
void K1MovieCycleEndInterrupted(uintptr_t owner) { k1_worker_end(&gate, owner); }

uint32_t K1MovieHoldExit(uintptr_t owner, uint32_t native, const uint32_t *stop)
{
    if (!owner || native || !stop || *stop)
        return 0;
    return k1_modal_wait_value(&gate, owner, 0, 0);
}
