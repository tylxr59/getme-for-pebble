#include "sync_state.h"
#include "pending_store.h"
#include <string.h>

static SyncState s_saved;
static bool s_has_saved;

static void normalize_for_storage(SyncState *dst, const SyncState *src) {
  memset(dst, 0, sizeof(*dst));
  dst->version = 1;
  dst->next_seq = src->next_seq;
  dst->ack_seq = src->ack_seq;
  dst->revision = src->revision;
  dst->clear_count = src->clear_count;
  if (src->clear_count > 0) {
    memcpy(dst->clear_ids, src->clear_ids,
           sizeof(dst->clear_ids[0]) * (size_t)src->clear_count);
  }
  dst->command = src->command;
  dst->command_seq = src->command_seq;
  if (src->command == COMMAND_ADD) {
    strncpy(dst->command_name, src->command_name, sizeof(dst->command_name) - 1);
  }
  dst->num_toggles = src->num_toggles;
  for (int i = 0; i < src->num_toggles; i++) {
    dst->toggles[i] = src->toggles[i];
    dst->toggles[i].sent = false;
  }
}

bool sync_state_load(SyncState *state) {
  SyncState saved;
  if (!pending_store_read(&saved, sizeof(saved)) || saved.version != 1 ||
      saved.num_toggles < 0 || saved.num_toggles > MAX_CHECKLIST_ITEMS ||
      (unsigned)saved.command > COMMAND_CLEAR ||
      saved.clear_count < 0 || saved.clear_count > MAX_CHECKLIST_ITEMS) {
    s_has_saved = false;
    return false;
  }
  saved.command_name[sizeof(saved.command_name) - 1] = '\0';
  for (int i = 0; i < saved.num_toggles; i++) saved.toggles[i].sent = false;
  *state = saved;
  normalize_for_storage(&s_saved, &saved);
  s_has_saved = true;
  return true;
}

bool sync_state_save(SyncState *state) {
  state->version = 1;
  SyncState normalized;
  normalize_for_storage(&normalized, state);
  if (s_has_saved && memcmp(&normalized, &s_saved, sizeof(SyncState)) == 0) {
    return true;
  }
  if (!pending_store_write(&normalized, sizeof(normalized))) {
    return false;
  }
  s_saved = normalized;
  s_has_saved = true;
  return true;
}
