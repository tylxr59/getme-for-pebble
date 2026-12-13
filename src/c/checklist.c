#include "checklist.h"
#include "util.h"

// constants
#define CURRENT_CHECKLIST_DATA_VERSION 4

// persistent storage keys
#define PERSIST_KEY_CHECKLIST_DATA_VERSION 50
#define PERSIST_KEY_CHECKLIST_LENGTH       100
#define PERSIST_KEY_CHECKLIST_NUM_CHECKED  101
#define PERSIST_KEY_CHECKLIST_REVISION     102
#define PERSIST_KEY_CHECKLIST_TOTAL        103
#define PERSIST_KEY_CHECKLIST_TRUNCATED    104
#define PERSIST_KEY_CHECKLIST_BLOCK_FIRST  300

static ChecklistItem s_checklist_items[MAX_CHECKLIST_ITEMS];
static ChecklistItem s_replace_items[MAX_CHECKLIST_ITEMS];

static int s_checklist_length;
static int s_checklist_num_checked;
static int s_replace_length;
static int s_replace_num_checked;
static bool s_replace_in_progress;

// Sync metadata so unchanged refreshes can skip re-sending the whole list.
static uint32_t s_cached_revision;
static int s_cached_total_items;
static bool s_memory_complete;

// Store the same 89-byte preview as v4 to leave space for the durable
// journal. Synced rows hold the full 160 bytes in memory.
typedef struct {
  int32_t server_id;
  char name[MAX_NAME_LENGTH];
  bool is_checked;
  uint8_t sublist_id;
} CachedItem;

#define ITEMS_PER_BLOCK (PERSIST_DATA_MAX_LENGTH / sizeof(CachedItem))
#define MAX_STORAGE_BLOCKS ((MAX_CHECKLIST_ITEMS + ITEMS_PER_BLOCK - 1) / ITEMS_PER_BLOCK)

// Tracks what is already persisted in flash to avoid rewriting unchanged blocks.
static bool s_saved_meta_valid;
static int s_saved_version;
static int s_saved_length;
static int s_saved_num_checked;
static uint32_t s_saved_revision;
static int s_saved_total_items;
static int s_saved_truncated;
static int s_saved_num_blocks;
static uint32_t s_saved_block_hash[MAX_STORAGE_BLOCKS];

static uint32_t hash_bytes(const void *data, size_t size) {
  const uint8_t *bytes = data;
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < size; i++) {
    hash = (hash ^ bytes[i]) * 16777619u;
  }
  return hash;
}

static void read_data_from_storage(void);
static void save_data_to_storage(void);

static bool checklist_length_is_valid(int length) {
  return length >= 0 && length <= MAX_CHECKLIST_ITEMS;
}

static int blocks_for_length(int length, int items_per_block) {
  if (length <= 0 || items_per_block <= 0) {
    return 0;
  }

  return (length + items_per_block - 1) / items_per_block;
}

static void reset_checklist(void) {
  memset(s_checklist_items, 0, sizeof(s_checklist_items));
  s_checklist_length = 0;
  s_checklist_num_checked = 0;
  s_cached_revision = 0;
  s_cached_total_items = 0;
  s_memory_complete = false;
  s_saved_meta_valid = false;
  s_saved_num_blocks = 0;
}

static void recount_checked_items(void) {
  s_checklist_num_checked = 0;
  for (int i = 0; i < s_checklist_length; i++) {
    if (s_checklist_items[i].is_checked) {
      s_checklist_num_checked++;
    }
  }
}

void checklist_init(void) {
  read_data_from_storage();
}

void checklist_deinit(void) {
  save_data_to_storage();
}

#define LEGACY_NAME_LENGTH 50

typedef struct {
  char name[LEGACY_NAME_LENGTH];
  bool is_checked;
  uint8_t sublist_id;
} LegacyV2ChecklistItem;

typedef struct {
  char name[MAX_NAME_LENGTH];
  bool is_checked;
  uint8_t sublist_id;
} LegacyV3ChecklistItem;

static bool migrate_v2_to_v4(void) {
  s_checklist_length = persist_read_int(PERSIST_KEY_CHECKLIST_LENGTH);
  if (!checklist_length_is_valid(s_checklist_length)) {
    reset_checklist();
    return false;
  }

  int old_items_per_block = PERSIST_DATA_MAX_LENGTH / sizeof(LegacyV2ChecklistItem);
  int old_block_size = old_items_per_block * sizeof(LegacyV2ChecklistItem);
  int num_old_blocks =
      blocks_for_length(s_checklist_length, old_items_per_block);

  LegacyV2ChecklistItem block_buf[PERSIST_DATA_MAX_LENGTH / sizeof(LegacyV2ChecklistItem)];

  for (int block = 0; block < num_old_blocks; block++) {
    if (persist_read_data(PERSIST_KEY_CHECKLIST_BLOCK_FIRST + block, block_buf,
                          old_block_size) != old_block_size) {
      reset_checklist();
      return false;
    }
    for (int j = 0; j < old_items_per_block; j++) {
      int i = block * old_items_per_block + j;
      if (i >= s_checklist_length) break;
      s_checklist_items[i].server_id = 0;
      strncpy(s_checklist_items[i].name, block_buf[j].name, LEGACY_NAME_LENGTH);
      s_checklist_items[i].name[LEGACY_NAME_LENGTH] = '\0';
      s_checklist_items[i].is_checked = block_buf[j].is_checked;
      s_checklist_items[i].sublist_id = block_buf[j].sublist_id;
    }
  }

  recount_checked_items();
  save_data_to_storage();
  return true;
}

static bool migrate_v3_to_v4(void) {
  s_checklist_length = persist_read_int(PERSIST_KEY_CHECKLIST_LENGTH);
  if (!checklist_length_is_valid(s_checklist_length)) {
    reset_checklist();
    return false;
  }

  int old_items_per_block = PERSIST_DATA_MAX_LENGTH / sizeof(LegacyV3ChecklistItem);
  int old_block_size = old_items_per_block * sizeof(LegacyV3ChecklistItem);
  int num_old_blocks =
      blocks_for_length(s_checklist_length, old_items_per_block);

  LegacyV3ChecklistItem block_buf[PERSIST_DATA_MAX_LENGTH / sizeof(LegacyV3ChecklistItem)];

  for (int block = 0; block < num_old_blocks; block++) {
    if (persist_read_data(PERSIST_KEY_CHECKLIST_BLOCK_FIRST + block, block_buf,
                          old_block_size) != old_block_size) {
      reset_checklist();
      return false;
    }
    for (int j = 0; j < old_items_per_block; j++) {
      int i = block * old_items_per_block + j;
      if (i >= s_checklist_length) break;
      s_checklist_items[i].server_id = 0;
      strncpy(s_checklist_items[i].name, block_buf[j].name, MAX_NAME_LENGTH - 1);
      s_checklist_items[i].name[MAX_NAME_LENGTH - 1] = '\0';
      s_checklist_items[i].is_checked = block_buf[j].is_checked;
      s_checklist_items[i].sublist_id = block_buf[j].sublist_id;
    }
  }

  recount_checked_items();
  save_data_to_storage();
  return true;
}

static void read_data_from_storage(void) {
  s_saved_meta_valid = false;
  s_saved_num_blocks = 0;
  s_cached_revision = 0;
  s_cached_total_items = 0;
  s_memory_complete = false;

  int saved_version = persist_read_int(PERSIST_KEY_CHECKLIST_DATA_VERSION);

  if (saved_version == 2) {
    migrate_v2_to_v4();
    return;
  } else if (saved_version == 3) {
    migrate_v3_to_v4();
    return;
  } else if (saved_version != CURRENT_CHECKLIST_DATA_VERSION) {
    reset_checklist();
    return;
  }

  // load checklist information from storage
  s_checklist_length = persist_read_int(PERSIST_KEY_CHECKLIST_LENGTH);
  if (!checklist_length_is_valid(s_checklist_length)) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Invalid saved checklist length: %d",
            s_checklist_length);
    reset_checklist();
    return;
  }

  int num_blocks = blocks_for_length(s_checklist_length, ITEMS_PER_BLOCK);
  CachedItem items[ITEMS_PER_BLOCK];
  for (int block = 0; block < num_blocks; block++) {
    if (persist_read_data(PERSIST_KEY_CHECKLIST_BLOCK_FIRST + block,
                          items, sizeof(items)) != sizeof(items)) {
      reset_checklist();
      return;
    }
    s_saved_block_hash[block] = hash_bytes(items, sizeof(items));
    for (int j = 0; j < (int)ITEMS_PER_BLOCK; j++) {
      int i = block * ITEMS_PER_BLOCK + j;
      if (i >= s_checklist_length) break;
      ChecklistItem *item = &s_checklist_items[i];
      item->server_id = items[j].server_id;
      memcpy(item->name, items[j].name, MAX_NAME_LENGTH);
      item->name[MAX_NAME_LENGTH - 1] = '\0';
      utf8_trim_partial(item->name);
      item->is_checked = items[j].is_checked;
      item->sublist_id = items[j].sublist_id;
    }
  }

  recount_checked_items();

  uint32_t saved_rev = (uint32_t)persist_read_int(PERSIST_KEY_CHECKLIST_REVISION);
  int saved_total = persist_read_int(PERSIST_KEY_CHECKLIST_TOTAL);
  int saved_truncated = persist_read_int(PERSIST_KEY_CHECKLIST_TRUNCATED);
  if (saved_rev > 0 && saved_total >= s_checklist_length) {
    s_cached_revision = saved_rev;
    s_cached_total_items = saved_total;
    s_memory_complete = (saved_truncated == 0);
  }

  s_saved_version = CURRENT_CHECKLIST_DATA_VERSION;
  s_saved_length = s_checklist_length;
  s_saved_num_checked = persist_read_int(PERSIST_KEY_CHECKLIST_NUM_CHECKED);
  s_saved_revision = saved_rev;
  s_saved_total_items = saved_total;
  s_saved_truncated = saved_truncated;
  s_saved_num_blocks = num_blocks;
  s_saved_meta_valid = true;
}

static void save_data_to_storage(void) {
  if (!s_saved_meta_valid || s_saved_version != CURRENT_CHECKLIST_DATA_VERSION) {
    persist_write_int(PERSIST_KEY_CHECKLIST_DATA_VERSION, CURRENT_CHECKLIST_DATA_VERSION);
    s_saved_version = CURRENT_CHECKLIST_DATA_VERSION;
  }
  if (!s_saved_meta_valid || s_saved_length != s_checklist_length) {
    persist_write_int(PERSIST_KEY_CHECKLIST_LENGTH, s_checklist_length);
    s_saved_length = s_checklist_length;
  }
  if (!s_saved_meta_valid || s_saved_num_checked != s_checklist_num_checked) {
    persist_write_int(PERSIST_KEY_CHECKLIST_NUM_CHECKED, s_checklist_num_checked);
    s_saved_num_checked = s_checklist_num_checked;
  }

  int num_blocks = blocks_for_length(s_checklist_length, ITEMS_PER_BLOCK);
  int any_truncated = 0;
  for (int block = 0; block < num_blocks; block++) {
    CachedItem items[ITEMS_PER_BLOCK] = {0};
    for (int j = 0; j < (int)ITEMS_PER_BLOCK; j++) {
      int i = block * ITEMS_PER_BLOCK + j;
      if (i >= s_checklist_length) break;
      ChecklistItem *item = &s_checklist_items[i];
      items[j].server_id = item->server_id;
      if (strlen(item->name) >= MAX_NAME_LENGTH) {
        any_truncated = 1;
      }
      strncpy(items[j].name, item->name, MAX_NAME_LENGTH - 1);
      utf8_trim_partial(items[j].name);
      items[j].is_checked = item->is_checked;
      items[j].sublist_id = item->sublist_id;
    }
    uint32_t hash = hash_bytes(items, sizeof(items));
    if (!s_saved_meta_valid || block >= s_saved_num_blocks || s_saved_block_hash[block] != hash) {
      persist_write_data(PERSIST_KEY_CHECKLIST_BLOCK_FIRST + block, items, sizeof(items));
      s_saved_block_hash[block] = hash;
    }
  }
  s_saved_num_blocks = num_blocks;

  uint32_t meta_rev = s_memory_complete ? s_cached_revision : 0;
  int meta_total = s_memory_complete ? s_cached_total_items : 0;
  if (!s_saved_meta_valid || s_saved_revision != meta_rev) {
    persist_write_int(PERSIST_KEY_CHECKLIST_REVISION, (int)meta_rev);
    s_saved_revision = meta_rev;
  }
  if (!s_saved_meta_valid || s_saved_total_items != meta_total) {
    persist_write_int(PERSIST_KEY_CHECKLIST_TOTAL, meta_total);
    s_saved_total_items = meta_total;
  }
  if (!s_saved_meta_valid || s_saved_truncated != any_truncated) {
    persist_write_int(PERSIST_KEY_CHECKLIST_TRUNCATED, any_truncated);
    s_saved_truncated = any_truncated;
  }
  s_saved_meta_valid = true;
}

void checklist_set_sync_meta(uint32_t revision, int total_items) {
  s_cached_revision = revision;
  s_cached_total_items = total_items;
  s_memory_complete = (revision > 0);
}

void checklist_clear_cache_meta(void) {
  s_cached_revision = 0;
  s_cached_total_items = 0;
  s_memory_complete = false;
}

bool checklist_has_valid_cache_for_revision(uint32_t revision,
                                            int *out_total_items) {
  if (!s_memory_complete || revision == 0 || s_cached_revision != revision) {
    return false;
  }
  if (out_total_items != NULL) {
    *out_total_items = s_cached_total_items;
  }
  return true;
}

int checklist_get_num_items(void) {
  return s_checklist_length;
}

int checklist_get_num_items_checked(void) {
  return s_checklist_num_checked;
}

void checklist_begin_replace(void) {
  s_replace_length = 0;
  s_replace_num_checked = 0;
  s_replace_in_progress = true;
}

void checklist_add_remote_item(int32_t server_id, const char *name,
                               bool is_checked) {
  if (!s_replace_in_progress) {
    checklist_begin_replace();
  }

  if (s_replace_length >= MAX_CHECKLIST_ITEMS || name == NULL ||
      strlen(name) == 0) {
    return;
  }

  s_replace_items[s_replace_length].server_id = server_id;
  strncpy(s_replace_items[s_replace_length].name, name, SERVER_NAME_LENGTH - 1);
  s_replace_items[s_replace_length].name[SERVER_NAME_LENGTH - 1] = '\0';
  utf8_trim_partial(s_replace_items[s_replace_length].name);
  s_replace_items[s_replace_length].is_checked = is_checked;
  s_replace_items[s_replace_length].sublist_id = 0;

  if (is_checked) {
    s_replace_num_checked++;
  }

  s_replace_length++;
}

// Moves received items that are already shown back into their current rows.
// Items new to the watch follow in server order.
static void keep_current_order(void) {
  int next = 0;
  for (int i = 0; i < s_checklist_length && next < s_replace_length; i++) {
    for (int j = next; j < s_replace_length; j++) {
      if (s_replace_items[j].server_id != s_checklist_items[i].server_id) {
        continue;
      }
      ChecklistItem item = s_replace_items[j];
      memmove(&s_replace_items[next + 1], &s_replace_items[next],
              sizeof(ChecklistItem) * (j - next));
      s_replace_items[next++] = item;
      break;
    }
  }
}

void checklist_commit_replace(bool keep_order) {
  if (s_replace_in_progress) {
    if (keep_order) {
      keep_current_order();
    }
    memcpy(s_checklist_items, s_replace_items,
           sizeof(ChecklistItem) * s_replace_length);
    s_checklist_length = s_replace_length;
    s_checklist_num_checked = s_replace_num_checked;
    s_replace_in_progress = false;
  }

  save_data_to_storage();
}

void checklist_cancel_replace(void) {
  s_replace_length = 0;
  s_replace_num_checked = 0;
  s_replace_in_progress = false;
}

ChecklistItem *checklist_get_item_by_id(int id) {
  if (id < 0 || id >= s_checklist_length) {
    return NULL;
  }

  return &s_checklist_items[id];
}

int32_t checklist_get_server_id(int id) {
  if (id < 0 || id >= s_checklist_length) {
    return 0;
  }

  return s_checklist_items[id].server_id;
}

bool checklist_set_checked_by_server_id(int32_t server_id, bool is_checked) {
  for (int i = 0; i < s_checklist_length; i++) {
    if (s_checklist_items[i].server_id == server_id) {
      s_checklist_items[i].is_checked = is_checked;
      s_memory_complete = false;
      recount_checked_items();
      return true;
    }
  }

  return false;
}

bool checklist_toggle_by_server_id(int32_t server_id, bool is_checked) {
  for (int i = 0; i < s_checklist_length; i++) {
    if (s_checklist_items[i].server_id != server_id) {
      continue;
    }

    ChecklistItem item = s_checklist_items[i];
    item.is_checked = is_checked;
    if (is_checked) {
      memmove(&s_checklist_items[i], &s_checklist_items[i + 1],
              sizeof(ChecklistItem) * (s_checklist_length - i - 1));
      s_checklist_items[s_checklist_length - 1] = item;
    } else {
      memmove(&s_checklist_items[1], &s_checklist_items[0],
              sizeof(ChecklistItem) * i);
      s_checklist_items[0] = item;
    }
    s_memory_complete = false;
    recount_checked_items();
    return true;
  }

  return false;
}
