/*
 * Copyright © 2026 Frederick Koh
 *
 * This software is released into the public domain under The Unlicense.
 * You are free to use, modify, distribute, sublicense, and sell this software
 * for any purpose, commercial or non-commercial, without restriction.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND.
 *
 * See https://unlicense.org/ for the full license text.
 */

// A module of its own, not a partition of NvUtils26: it needs DeepStream.
module;

#include <gst/gst.h>

#include "gstnvdsmeta.h"

export module NvUtils26.DeepStream;

import std;
export import NvUtils26.Surface;

export namespace NvUtils26 {

// The elements of a GList of metadata
template <typename T>
auto listOf(GList* list) {
  std::vector<T*> items;
  for (; list; list = list->next) items.push_back(static_cast<T*>(list->data));
  return items;
}

// Where raw DeepStream numbers become typed ones
inline ImageUtils26::Box toBox(const NvOSD_RectParams& r) {
  return {ImageUtils26::BoxLeft{static_cast<float>(r.left)},
          ImageUtils26::BoxTop{static_cast<float>(r.top)},
          ImageUtils26::BoxWidth{static_cast<float>(r.width)},
          ImageUtils26::BoxHeight{static_cast<float>(r.height)}};
}

class MetaLock {
 public:
  explicit MetaLock(NvDsBatchMeta* batch) : m_batch(batch) {
    nvds_acquire_meta_lock(m_batch);
  }
  ~MetaLock() { nvds_release_meta_lock(m_batch); }
  MetaLock(const MetaLock&) = delete;
  MetaLock& operator=(const MetaLock&) = delete;

 private:
  NvDsBatchMeta* m_batch;
};

// Label position: above the box, but never off the top of the frame
inline void placeText(NvOSD_TextParams& text, const NvOSD_RectParams& rect) {
  static char font[] = "Serif";
  constexpr float labelRise = 10;
  text.x_offset = std::max(0.f, static_cast<float>(rect.left));
  text.y_offset = std::max(0.f, static_cast<float>(rect.top) - labelRise);
  text.font_params.font_name = font;
  text.font_params.font_size = 11;
  text.font_params.font_color = {1, 1, 1, 1};
  text.set_bg_clr = 1;
  text.text_bg_clr = {0, 0, 0, 1};
}

inline void addDetection(NvDsFrameMeta& frame, const ImageUtils26::Box& box,
                         const std::string& label) {
  NvDsObjectMeta* object =
      nvds_acquire_obj_meta_from_pool(frame.base_meta.batch_meta);
  NvOSD_RectParams& rect = object->rect_params;
  rect.left = box.left.value;
  rect.top = box.top.value;
  rect.width = box.width.value;
  rect.height = box.height.value;
  rect.has_bg_color = 0;
  rect.bg_color = {1, 1, 0, 0.4};
  rect.border_width = 3;
  rect.border_color = {1, 0, 0, 1};

  object->object_id = UNTRACKED_OBJECT_ID;
  g_strlcpy(object->obj_label, label.c_str(), sizeof object->obj_label);
  object->text_params.display_text = g_strdup(label.c_str());
  placeText(object->text_params, rect);
  nvds_add_obj_meta_to_frame(&frame, object, nullptr);
}

inline void addClassification(NvDsObjectMeta& object, unsigned componentId,
                              const std::string& label) {
  NvDsBatchMeta* batch = object.base_meta.batch_meta;
  NvDsClassifierMeta* classifier =
      nvds_acquire_classifier_meta_from_pool(batch);
  classifier->unique_component_id = componentId;
  NvDsLabelInfo* info = nvds_acquire_label_info_meta_from_pool(batch);
  g_strlcpy(info->result_label, label.c_str(), sizeof info->result_label);
  nvds_add_label_info_meta_to_classifier(classifier, info);
  nvds_add_classifier_meta_to_object(&object, classifier);

  const MetaLock lock{batch};
  NvOSD_TextParams& text = object.text_params;
  if (text.display_text) {
    char* joined =
        g_strconcat(text.display_text, " ", label.c_str(), nullptr);
    g_free(text.display_text);
    text.display_text = joined;
  } else {
    text.display_text = g_strdup(label.c_str());
    placeText(text, object.rect_params);
  }
}

}  // namespace NvUtils26
