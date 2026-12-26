#pragma once

#include "LazyText.h"
#include "ViewPresets.h"

#include <QString>

#include <atomic>

namespace ms {

// Reads the axis-aligned bounding box of an STL (binary or ASCII) or OBJ file.
// Used to compute the shared zoom and as an early "is the model readable" check.
// Pure function, safe to call from a worker thread.
//
// Returns false and fills *error (user-facing, translated) when the file cannot be opened,
// is empty, truncated, has an unsupported extension, contains no vertices,
// or contains non-finite coordinates.
bool readModelBounds(const QString& path, Bounds* out, QString* error);

// Same, but polls *cancel (may be null) at least every 64 KB / 4096 lines; when it becomes
// true the read stops and returns false with error "Отменено". `errorText`, when given,
// receives the same error in a form that can be translated again later.
bool readModelBounds(const QString& path, Bounds* out, QString* error,
                     const std::atomic_bool* cancel, LazyText* errorText = nullptr);

}  // namespace ms
