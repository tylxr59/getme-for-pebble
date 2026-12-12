#include <assert.h>
#include "checklist.h"

static unsigned char slots[326][256];
static int sizes[326];

int persist_read_data(int key, void *data, size_t size) {
  if (sizes[key] != (int)size) return -1;
  memcpy(data, slots[key], size);
  return size;
}

int persist_write_data(int key, const void *data, size_t size) {
  assert(key < 326 && size <= sizeof(slots[key]));
  memcpy(slots[key], data, size);
  sizes[key] = size;
  return size;
}

int persist_read_int(int key) {
  int value = 0;
  persist_read_data(key, &value, sizeof(value));
  return value;
}

int persist_write_int(int key, int value) {
  return persist_write_data(key, &value, sizeof(value));
}

int main(void) {
  char name[161];
  memset(name, 'a', 160);
  memcpy(name + 88, "🥑", 4);
  name[160] = 0;
  checklist_init();
  checklist_begin_replace();
  for (int i = 1; i <= 52; i++) checklist_add_remote_item(i, name, i == 52);
  checklist_commit_replace(false);
  assert(strcmp(checklist_get_item_by_id(51)->name, name) == 0);
  assert(checklist_toggle_by_server_id(1, true));
  assert(strcmp(checklist_get_item_by_id(51)->name, name) == 0);
  checklist_deinit();

  // v4 stores two 96-byte previews per block. The split emoji is omitted.
  assert(persist_read_int(50) == 4 && sizes[325] == 192);
  checklist_init();
  assert(checklist_get_num_items() == 52 && checklist_get_num_items_checked() == 2);
  assert(checklist_get_server_id(51) == 1);
  assert(strlen(checklist_get_item_by_id(51)->name) == 88);
  return 0;
}
