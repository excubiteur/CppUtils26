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

module;

#include <gst/gst.h>

export module GstUtils26:Guard;

import std;

export namespace GstUtils26 {

// Exceptions must not unwind into GStreamer's C frames
template <typename R, typename F>
R guarded(GstElement* element, R onError, F&& f) noexcept {
  try {
    return std::forward<F>(f)();
  } catch (const std::exception& e) {
    GST_ELEMENT_ERROR(element, LIBRARY, FAILED, (NULL), ("%s", e.what()));
  } catch (...) {
    GST_ELEMENT_ERROR(element, LIBRARY, FAILED, (NULL), ("unknown exception"));
  }
  return onError;
}

// A read mapping of a buffer, unmapped on destruction
class BufferMap {
 public:
  explicit BufferMap(GstBuffer* buffer)
      : m_buffer(buffer),
        m_mapped(gst_buffer_map(buffer, &m_info, GST_MAP_READ)) {}
  ~BufferMap() {
    if (m_mapped) gst_buffer_unmap(m_buffer, &m_info);
  }
  BufferMap(const BufferMap&) = delete;
  BufferMap& operator=(const BufferMap&) = delete;

  explicit operator bool() const { return m_mapped; }

  template <typename T>
  T* as() const {
    return reinterpret_cast<T*>(m_info.data);
  }

 private:
  GstBuffer* m_buffer;
  GstMapInfo m_info{};
  bool m_mapped;
};

}  // namespace GstUtils26
