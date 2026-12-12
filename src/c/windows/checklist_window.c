/**
 * The main checklist window, showing the the list of items with their
 * associated checkboxes.
 */

#include "checklist_window.h"
#include "../checklist.h"
#include "../messaging.h"
#include "../settings.h"
#include "dialog_message_window.h"

#define HIGHLIGHT_COLOR GColorArmyGreen

static Window *s_main_window;
static MenuLayer *s_menu_layer;
static StatusBarLayer *s_status_bar;
static TextLayer *s_status_msg_layer;
static TextLayer *s_empty_msg_layer;

static GBitmap *s_tick_black_bitmap;
static GBitmap *s_tick_white_bitmap;
static GBitmap *s_add_bitmap_black;
static GBitmap *s_add_bitmap_white;

static GTextAttributes *s_text_att;

static DictationSession *s_dictation_session;

// Set when the app was opened with Quick Launch and the setting is on.
static bool s_start_dictation_on_appear;

// Declare a buffer for the DictationSession
static char s_last_text[MAX_NAME_LENGTH];

// buffer to hold alert messages
static char s_error_msg[64];
static char s_status_msg[64];
static GRect s_menu_default_frame;

static void set_status_message(const char *message) {
  if (s_status_msg_layer == NULL || s_menu_layer == NULL) {
    return;
  }

  bool has_message = message != NULL && strlen(message) > 0;
  layer_set_hidden(text_layer_get_layer(s_status_msg_layer), !has_message);
  layer_set_frame(menu_layer_get_layer(s_menu_layer), s_menu_default_frame);

  if (has_message) {
    text_layer_set_text(s_status_msg_layer, message);
  }
}

static const char *const CLEAR_COMPLETED_TEXT = "Clear completed";

#ifdef PBL_TOUCH
// The row highlighted when the current touch began. Touch navigation moves
// the highlight to a tapped row before reporting the tap, so this is the only
// way to tell a tap on the highlighted row from a tap elsewhere.
static int s_touchdown_row = -1;
#endif

// Returns the font used for checklist item text
static GFont get_item_font(void) {
  return fonts_get_system_font(settings_larger_font() ? FONT_KEY_GOTHIC_28_BOLD
                                                      : FONT_KEY_GOTHIC_24_BOLD);
}

// How far above true center to place single-line text so its glyphs look
// vertically centered (the larger font has more padding above the glyphs)
static int16_t get_item_font_center_offset(void) {
  return settings_larger_font() ? 5 : 2;
}

// Scroll only the selected row, and only if wrapping would hide text.
#define MARQUEE_START_MS 750
#define MARQUEE_END_MS 1200
#define MARQUEE_STEP_MS 80
#define MARQUEE_STEP_PX 2

static AppTimer *s_marquee_timer;
static int s_marquee_row = -1;
static int16_t s_marquee_offset;
static int16_t s_marquee_end;
static int16_t s_marquee_height;
static bool s_visible;

static void stop_marquee(void) {
  if (s_marquee_timer) app_timer_cancel(s_marquee_timer);
  s_marquee_timer = NULL;
  s_marquee_row = -1;
  s_marquee_offset = 0;
  s_marquee_end = 0;
}

static void marquee_tick(void *context) {
  s_marquee_timer = NULL;
  if (!s_visible || !s_marquee_end) return;
  if (menu_layer_get_selected_index(s_menu_layer).row != s_marquee_row) {
    stop_marquee();
    return;
  }

  if (s_marquee_offset == s_marquee_end) {
    s_marquee_offset = 0;
  } else {
    s_marquee_offset += MARQUEE_STEP_PX;
    if (s_marquee_offset > s_marquee_end) s_marquee_offset = s_marquee_end;
  }
  layer_mark_dirty(menu_layer_get_layer(s_menu_layer));
  uint32_t delay = MARQUEE_STEP_MS;
  if (s_marquee_offset == 0) delay = MARQUEE_START_MS;
  if (s_marquee_offset == s_marquee_end) delay = MARQUEE_END_MS;
  s_marquee_timer = app_timer_register(delay, marquee_tick, NULL);
}

static void selection_changed(MenuLayer *menu, MenuIndex next, MenuIndex old, void *context) {
  stop_marquee();
}

static bool draw_marquee(GContext *ctx, const char *text, GFont font, GRect bounds,
                          int16_t width) {
  if (!s_visible) return false;

  if (!s_marquee_end) {
    GSize wrapped = graphics_text_layout_get_content_size(
        text, font, GRect(0, 0, width, 500), GTextOverflowModeWordWrap, GTextAlignmentLeft);
    if (wrapped.h <= bounds.size.h && wrapped.w <= width) return false;

    GSize line = graphics_text_layout_get_content_size(
        text, font, GRect(0, 0, 5000, 100), GTextOverflowModeWordWrap, GTextAlignmentLeft);
    if (line.w <= width) return false;
    s_marquee_end = line.w - width;
    s_marquee_height = line.h;
    s_marquee_timer = app_timer_register(MARQUEE_START_MS, marquee_tick, NULL);
  }

  int16_t y = (bounds.size.h - s_marquee_height) / 2 - get_item_font_center_offset();
  graphics_draw_text(ctx, text, font,
                     GRect(CHECKLIST_CELL_MARGIN - s_marquee_offset, y,
                           width + s_marquee_end + 2, bounds.size.h),
                     GTextOverflowModeWordWrap, GTextAlignmentLeft, NULL);
  // The menu clips to the row. Mask its gutters before drawing the checkbox.
  graphics_context_set_fill_color(ctx, HIGHLIGHT_COLOR);
  graphics_fill_rect(ctx, GRect(0, 0, CHECKLIST_CELL_MARGIN, bounds.size.h), 0, GCornerNone);
  int16_t right = CHECKLIST_CELL_MARGIN + width;
  graphics_fill_rect(ctx, GRect(right, 0, bounds.size.w - right, bounds.size.h), 0, GCornerNone);
  return true;
}

// Draws a plain label cell (e.g. "Clear completed") in the item font
static void draw_label_cell(GContext *ctx, Layer *cell_layer,
                            const char *text) {
  if (!settings_larger_font()) {
    menu_cell_basic_draw(ctx, cell_layer, text, NULL, NULL);
    return;
  }

  GRect bounds = layer_get_bounds(cell_layer);
  GFont font = get_item_font();

  graphics_context_set_text_color(ctx,
                                  menu_cell_layer_is_highlighted(cell_layer)
                                      ? GColorWhite
                                      : GColorBlack);

  GRect text_bounds =
      GRect(CHECKLIST_CELL_MARGIN, 0,
            bounds.size.w - CHECKLIST_CELL_MARGIN * 2, bounds.size.h);

  // center the text vertically (it may wrap onto multiple lines)
  GSize text_size = graphics_text_layout_get_content_size(
      text, font, text_bounds, GTextOverflowModeTrailingEllipsis,
      GTextAlignmentLeft);
  text_bounds.origin.y =
      (bounds.size.h - text_size.h) / 2 - get_item_font_center_offset();
  text_bounds.size.h = text_size.h;

  graphics_draw_text(ctx, text, font, text_bounds,
                     GTextOverflowModeTrailingEllipsis,
                     PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft),
                     s_text_att);
}

static void draw_add_button(GContext *ctx, Layer *cell_layer) {
  GRect bounds = layer_get_bounds(cell_layer);
  GRect bitmap_bounds = gbitmap_get_bounds(s_add_bitmap_black);

  GPoint pos;
  pos.x = (bounds.size.w / 2) - (bitmap_bounds.size.w / 2);
  pos.y = (bounds.size.h / 2) - (bitmap_bounds.size.h / 2);

  graphics_context_set_compositing_mode(ctx, GCompOpSet);

  GBitmap *imageToUse = s_tick_black_bitmap;

  if (menu_cell_layer_is_highlighted(cell_layer)) {
    imageToUse = s_add_bitmap_white;
  } else {
    imageToUse = s_add_bitmap_black;
  }

  graphics_draw_bitmap_in_rect(
      ctx, imageToUse,
      GRect(pos.x, pos.y, bitmap_bounds.size.w, bitmap_bounds.size.h));
}

static void dictation_session_callback(DictationSession *session,
                                       DictationSessionStatus status,
                                       char *transcription, void *context) {

  // Print the results of a transcription attempt
  APP_LOG(APP_LOG_LEVEL_INFO, "Dictation status: %d", (int)status);

  if (status == DictationSessionStatusSuccess) {
    messaging_send_add_request(transcription);
  }
}

static uint16_t get_num_rows_callback(MenuLayer *menu_layer,
                                      uint16_t section_index, void *context) {
  if (checklist_get_num_items() == 0) {
    return 1;
  } else {
    if (checklist_get_num_items_checked() > 0) {
      return checklist_get_num_items() + 2;
    } else {
      return checklist_get_num_items() + 1;
    }
  }
}

static void draw_checkbox_cell(GContext *ctx, Layer *cell_layer,
                               MenuIndex *cell_index) {
  int id = cell_index->row - 1;

  ChecklistItem *item = checklist_get_item_by_id(id);
  if (item == NULL) {
    return;
  }

  GRect bounds = layer_get_bounds(cell_layer);

  GFont font = get_item_font();
  int16_t width = PBL_IF_ROUND_ELSE(bounds.size.w - CHECKLIST_WINDOW_BOX_SIZE * 4,
                                    bounds.size.w - CHECKLIST_CELL_MARGIN * 2 -
                                        CHECKLIST_WINDOW_BOX_SIZE * 2);
  GRect text_bounds = GRect(CHECKLIST_CELL_MARGIN, 0, width, bounds.size.h);
  GTextAlignment alignment = GTextAlignmentLeft;

  bool highlighted = menu_cell_layer_is_highlighted(cell_layer);
  GColor foreground = highlighted ? GColorWhite : GColorBlack;
  graphics_context_set_text_color(ctx, foreground);

  // During animated selection changes the previous row may still draw highlighted.
  bool focused = highlighted && menu_layer_get_selected_index(s_menu_layer).row == cell_index->row;
  if (focused && s_marquee_row != cell_index->row) {
    stop_marquee();
    s_marquee_row = cell_index->row;
  }
  bool scrolling = focused && draw_marquee(ctx, item->name, font, bounds, width);
  if (!scrolling && bounds.size.h == CHECKLIST_CELL_MIN_HEIGHT && !settings_larger_font()) {
    menu_cell_basic_draw(ctx, cell_layer, item->name, NULL, NULL);
  } else if (!scrolling) {
    if (bounds.size.h == CHECKLIST_CELL_MIN_HEIGHT) {
      // a single line in a fixed-height cell: center it vertically, and match
      // the alignment menu_cell_basic_draw would have used
      GSize text_size = graphics_text_layout_get_content_size(
          item->name, font, text_bounds, GTextOverflowModeTrailingEllipsis,
          alignment);
      text_bounds.origin.y =
          (bounds.size.h - text_size.h) / 2 - get_item_font_center_offset();
      alignment = PBL_IF_ROUND_ELSE(GTextAlignmentCenter, alignment);
    }

    graphics_draw_text(ctx, item->name, font, text_bounds,
                       GTextOverflowModeTrailingEllipsis, alignment,
                       s_text_att);
  }

  graphics_context_set_stroke_color(ctx, foreground);
  GRect bitmap_bounds = gbitmap_get_bounds(s_tick_black_bitmap);
  GBitmap *imageToUse = highlighted ? s_tick_white_bitmap : s_tick_black_bitmap;

  // on round watches, only show the checkbox for the selected item
  bool show_checkbox = true;

#ifdef PBL_ROUND
  show_checkbox = menu_cell_layer_is_highlighted(cell_layer);
#endif

  if (show_checkbox) {
    GRect r = GRect(bounds.size.w - (2 * CHECKLIST_WINDOW_BOX_SIZE),
                    (bounds.size.h / 2) - (CHECKLIST_WINDOW_BOX_SIZE / 2),
                    CHECKLIST_WINDOW_BOX_SIZE, CHECKLIST_WINDOW_BOX_SIZE);

    graphics_draw_rect(ctx, r);

    if (item->is_checked) {
      // draw the checkmark
      graphics_context_set_compositing_mode(ctx, GCompOpSet);
      graphics_draw_bitmap_in_rect(ctx, imageToUse,
                                   GRect(r.origin.x, r.origin.y - 3,
                                         bitmap_bounds.size.w,
                                         bitmap_bounds.size.h));
    }
  }

  // Keep the strike within the text area as the name scrolls underneath.
  if (item->is_checked) {
    graphics_context_set_stroke_width(ctx, 1);

    GPoint strike_start_point, strike_end_point;

    strike_start_point.y = bounds.size.h / 2;
    strike_end_point.y = bounds.size.h / 2;

    if (!scrolling && bounds.size.h == CHECKLIST_CELL_MIN_HEIGHT) {
      GSize text_size = graphics_text_layout_get_content_size(
          item->name, font, bounds, GTextOverflowModeTrailingEllipsis,
          PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft));

// draw centered for round, left-aligned for rect
#ifdef PBL_ROUND
      strike_start_point.x = (bounds.size.w / 2) - (text_size.w / 2);
      strike_end_point.x = (bounds.size.w / 2) + (text_size.w / 2);
#else
      strike_start_point.x = CHECKLIST_CELL_MARGIN;
      strike_end_point.x = CHECKLIST_CELL_MARGIN + text_size.w;
#endif

    } else {
      // otherwise, draw a full-width line

#ifdef PBL_ROUND
      strike_start_point.x = text_bounds.origin.x + CHECKLIST_CELL_MARGIN;
      strike_end_point.x =
          text_bounds.origin.x + text_bounds.size.w - CHECKLIST_CELL_MARGIN;
#else
      strike_start_point.x = CHECKLIST_CELL_MARGIN;
      strike_end_point.x = CHECKLIST_CELL_MARGIN + text_bounds.size.w;
#endif
    }

    graphics_draw_line(ctx, strike_start_point, strike_end_point);
  }
}

static void draw_row_callback(GContext *ctx, Layer *cell_layer,
                              MenuIndex *cell_index, void *context) {
  layer_set_hidden(text_layer_get_layer(s_empty_msg_layer),
                   (checklist_get_num_items() != 0));

  if (cell_index->row == 0) {
    // draw the add action
    draw_add_button(ctx, cell_layer);
  } else if (cell_index->row == checklist_get_num_items() + 1) {
    // draw the clear action
    draw_label_cell(ctx, cell_layer, CLEAR_COMPLETED_TEXT);
  } else {
    // draw the checkbox
    draw_checkbox_cell(ctx, cell_layer, cell_index);
  }
}

// Measures text in the item font and clamps to the cell height limits
static int16_t get_text_cell_height(const char *text, int width) {
  GSize size = graphics_text_layout_get_content_size_with_attributes(
      text, get_item_font(), GRect(0, 0, width, 500),
      GTextOverflowModeTrailingEllipsis,
      PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft), NULL);

  if (size.h > CHECKLIST_CELL_MAX_HEIGHT) {
    return CHECKLIST_CELL_MAX_HEIGHT;
  } else if (size.h < CHECKLIST_CELL_MIN_HEIGHT) {
    return CHECKLIST_CELL_MIN_HEIGHT;
  } else {
    return size.h + CHECKLIST_CELL_MARGIN * 2;
  }
}

static int16_t get_cell_height_callback(struct MenuLayer *menu_layer,
                                        MenuIndex *cell_index,
                                        void *callback_context) {
  int screen_width =
      layer_get_bounds(window_get_root_layer(s_main_window)).size.w;

  if (cell_index->row == 0) {
    return CHECKLIST_CELL_MIN_HEIGHT;
  } else if (cell_index->row == checklist_get_num_items() + 1) {
    // with the standard font, the clear row always fits a single line; the
    // larger font may need to wrap
    if (!settings_larger_font()) {
      return CHECKLIST_CELL_MIN_HEIGHT;
    }
    return get_text_cell_height(CLEAR_COMPLETED_TEXT,
                                screen_width - CHECKLIST_CELL_MARGIN * 2);
  } else {
    ChecklistItem *item = checklist_get_item_by_id(cell_index->row - 1);
    if (item == NULL) {
      return CHECKLIST_CELL_MIN_HEIGHT;
    }

    int width = PBL_IF_ROUND_ELSE(screen_width - CHECKLIST_WINDOW_BOX_SIZE * 4,
                                  screen_width - CHECKLIST_CELL_MARGIN * 2 -
                                      CHECKLIST_WINDOW_BOX_SIZE * 2);
    return get_text_cell_height(item->name, width);
  }
}

static void select_callback(struct MenuLayer *menu_layer, MenuIndex *cell_index,
                            void *callback_context) {
  // the select button is handled manually, so guard against a stale index
  if (cell_index->row >= get_num_rows_callback(menu_layer, 0, NULL)) {
    return;
  }

  if (cell_index->row == 0) {
    // the first row is always the "add" button
    if (s_dictation_session != NULL) {
      dictation_session_start(s_dictation_session);
    } else {
      dialog_settings_window_push(
          "Use phone settings to configure GetMe.");
    }
  } else if (cell_index->row == checklist_get_num_items() + 1) {
    // the last row is always the "clear completed" button
    messaging_send_clear_checked_request();

  } else {
    int id = cell_index->row - 1;
    ChecklistItem *item = checklist_get_item_by_id(id);
    if (item == NULL) {
      return;
    }
    messaging_send_toggle_request(checklist_get_server_id(id),
                                  !item->is_checked);
  }
}

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  MenuIndex index = menu_layer_get_selected_index(s_menu_layer);
  select_callback(s_menu_layer, &index, NULL);
}

#ifdef PBL_TOUCH
static void touch_handler(const TouchEvent *event, void *context) {
  if (event->type == TouchEvent_Touchdown && s_menu_layer != NULL) {
    s_touchdown_row = menu_layer_get_selected_index(s_menu_layer).row;
  }
}
#endif

// Only touch navigation reaches the MenuLayer's select callback (the select
// button goes through select_click_handler), so taps are filtered here:
// tapping a row that isn't highlighted just highlights it, and a second tap
// acts on it, so stray taps can't check items off.
static void menu_select_callback(struct MenuLayer *menu_layer,
                                 MenuIndex *cell_index,
                                 void *callback_context) {
#ifdef PBL_TOUCH
  int touchdown_row = s_touchdown_row;
  s_touchdown_row = -1;
  if (touchdown_row >= 0 && cell_index->row != touchdown_row) {
    return;
  }
#endif
  select_callback(menu_layer, cell_index, callback_context);
}

// A short, subtle pulse to signal that the selection wrapped around
static void vibe_wrap_pulse(void) {
  static const uint32_t segments[] = {40};
  vibes_enqueue_custom_pattern((VibePattern){
      .durations = segments,
      .num_segments = ARRAY_LENGTH(segments),
  });
}

static void up_down_click_handler(ClickRecognizerRef recognizer,
                                  void *context) {
  bool up = (click_recognizer_get_button_id(recognizer) == BUTTON_ID_UP);
  uint16_t num_rows = get_num_rows_callback(s_menu_layer, 0, NULL);
  MenuIndex index = menu_layer_get_selected_index(s_menu_layer);

  // wrap only on a fresh press, so holding a button stops at the end
  if (settings_wrap_around() && num_rows > 1 &&
      !click_recognizer_is_repeating(recognizer)) {
    if (up && index.row == 0) {
      menu_layer_set_selected_index(s_menu_layer, MenuIndex(0, num_rows - 1),
                                    MenuRowAlignBottom, true);
      vibe_wrap_pulse();
      return;
    } else if (!up && index.row >= num_rows - 1) {
      menu_layer_set_selected_index(s_menu_layer, MenuIndex(0, 0),
                                    MenuRowAlignTop, true);
      vibe_wrap_pulse();
      return;
    }
  }

  menu_layer_set_selected_next(s_menu_layer, up, MenuRowAlignCenter, true);
}

static void click_config_provider(void *context) {
  window_single_repeating_click_subscribe(BUTTON_ID_UP, 100,
                                          up_down_click_handler);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, 100,
                                          up_down_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
}

static void window_load(Window *window) {
  checklist_init();

  Layer *window_layer = window_get_root_layer(window);
  GRect windowBounds = layer_get_bounds(window_layer);
#ifdef PBL_ROUND
  GRect bounds = windowBounds;
#else
  GRect bounds = GRect(0, STATUS_BAR_LAYER_HEIGHT, windowBounds.size.w,
                       windowBounds.size.h - STATUS_BAR_LAYER_HEIGHT);
#endif
  s_menu_default_frame = bounds;

  s_text_att = graphics_text_attributes_create();

#ifdef PBL_ROUND
  graphics_text_attributes_enable_screen_text_flow(s_text_att,
                                                   CHECKLIST_CELL_MARGIN * 2);
#endif

  s_tick_black_bitmap = gbitmap_create_with_resource(RESOURCE_ID_TICK_BLACK);
  s_tick_white_bitmap = gbitmap_create_with_resource(RESOURCE_ID_TICK_WHITE);
  s_add_bitmap_black = gbitmap_create_with_resource(RESOURCE_ID_ADD_BLACK);
  s_add_bitmap_white = gbitmap_create_with_resource(RESOURCE_ID_ADD_WHITE);

  s_menu_layer = menu_layer_create(bounds);
  window_set_click_config_provider(window, click_config_provider);
  menu_layer_set_center_focused(s_menu_layer, PBL_IF_ROUND_ELSE(true, false));
  menu_layer_set_callbacks(
      s_menu_layer, NULL,
      (MenuLayerCallbacks){
          .get_num_rows =
              (MenuLayerGetNumberOfRowsInSectionsCallback)get_num_rows_callback,
          .draw_row = (MenuLayerDrawRowCallback)draw_row_callback,
          .get_cell_height =
              (MenuLayerGetCellHeightCallback)get_cell_height_callback,
          .selection_changed = selection_changed,
          .select_click = (MenuLayerSelectCallback)menu_select_callback,
      });
#ifdef PBL_TOUCH
  touch_service_subscribe(touch_handler, NULL);
#endif

  window_set_background_color(window, BG_COLOR);
  menu_layer_set_normal_colors(s_menu_layer, BG_COLOR, GColorBlack);
  menu_layer_set_highlight_colors(s_menu_layer, HIGHLIGHT_COLOR, GColorWhite);

  layer_add_child(window_layer, menu_layer_get_layer(s_menu_layer));

  s_status_bar = status_bar_layer_create();
  layer_add_child(window_layer, status_bar_layer_get_layer(s_status_bar));

  status_bar_layer_set_colors(s_status_bar, BG_COLOR, GColorBlack);

  s_status_msg_layer =
      text_layer_create(GRect(0, 0, windowBounds.size.w,
                              STATUS_BAR_LAYER_HEIGHT));
  text_layer_set_text(s_status_msg_layer, "");
  text_layer_set_background_color(s_status_msg_layer, HIGHLIGHT_COLOR);
  text_layer_set_text_color(s_status_msg_layer, GColorWhite);
  text_layer_set_text_alignment(s_status_msg_layer, GTextAlignmentCenter);
  text_layer_set_font(s_status_msg_layer,
                      fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  layer_set_hidden(text_layer_get_layer(s_status_msg_layer), true);
  layer_add_child(window_layer, text_layer_get_layer(s_status_msg_layer));

  // Create dictation session
  s_dictation_session = dictation_session_create(
      sizeof(s_last_text), dictation_session_callback, NULL);
  s_start_dictation_on_appear = s_dictation_session != NULL &&
                                launch_reason() == APP_LAUNCH_QUICK_LAUNCH &&
                                settings_quick_launch_voice();

  s_empty_msg_layer = text_layer_create(PBL_IF_ROUND_ELSE(
      GRect(0, bounds.size.h / 2 + 40, bounds.size.w, bounds.size.h),
      GRect(0, bounds.size.h / 2 + 25, bounds.size.w, bounds.size.h)));

  text_layer_set_text(s_empty_msg_layer, "No items");
  text_layer_set_background_color(s_empty_msg_layer, GColorClear);
  text_layer_set_text_alignment(s_empty_msg_layer, GTextAlignmentCenter);
  text_layer_set_font(s_empty_msg_layer,
                      fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
  layer_add_child(window_layer, text_layer_get_layer(s_empty_msg_layer));

}

static void window_appear(Window *window) {
  s_visible = true;
  layer_mark_dirty(menu_layer_get_layer(s_menu_layer));
  // Only on first appearance; dictation closing re-triggers appear.
  if (s_start_dictation_on_appear) {
    s_start_dictation_on_appear = false;
    dictation_session_start(s_dictation_session);
  }
}

static void window_disappear(Window *window) {
  s_visible = false;
  stop_marquee();
}

static void window_unload(Window *window) {
  stop_marquee();
#ifdef PBL_TOUCH
  touch_service_unsubscribe();
#endif
  checklist_deinit();

  graphics_text_attributes_destroy(s_text_att);

  menu_layer_destroy(s_menu_layer);
  s_menu_layer = NULL;
  status_bar_layer_destroy(s_status_bar);
  text_layer_destroy(s_status_msg_layer);
  text_layer_destroy(s_empty_msg_layer);
  dictation_session_destroy(s_dictation_session);

  gbitmap_destroy(s_tick_black_bitmap);
  gbitmap_destroy(s_tick_white_bitmap);
  gbitmap_destroy(s_add_bitmap_black);
  gbitmap_destroy(s_add_bitmap_white);

  window_destroy(window);
  s_main_window = NULL;
}

void checklist_window_push(void) {
  if (!s_main_window) {
    s_main_window = window_create();
    window_set_window_handlers(s_main_window, (WindowHandlers){
                                                  .load = window_load,
                                                  .appear = window_appear,
                                                  .disappear = window_disappear,
                                                  .unload = window_unload,
                                              });
  }
  window_stack_push(s_main_window, true);
}

void checklist_window_refresh(void) {
  if (messaging_get_status(s_status_msg, sizeof(s_status_msg))) {
    set_status_message(s_status_msg);
  } else {
    set_status_message(NULL);
  }

  if (messaging_consume_last_error(s_error_msg, sizeof(s_error_msg))) {
    dialog_settings_window_push(s_error_msg);
  }

  if (s_menu_layer != NULL) {
    stop_marquee();
    menu_layer_reload_data(s_menu_layer);
    uint16_t num_rows = get_num_rows_callback(s_menu_layer, 0, NULL);
    MenuIndex index = menu_layer_get_selected_index(s_menu_layer);
    if (num_rows > 0 && index.row >= num_rows) {
      menu_layer_set_selected_index(s_menu_layer, MenuIndex(0, num_rows - 1),
                                    MenuRowAlignCenter, false);
    }
  }
}
