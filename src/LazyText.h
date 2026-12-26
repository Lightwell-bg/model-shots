#pragma once

#include <QString>

#include <functional>

namespace ms {

// A user-facing text that is translated when it is asked for, so that a message kept on screen
// (thumbnail reason, frame status) can follow a language switch. An empty function means "no
// text". Values (paths, numbers, program output) are captured; translation happens inside.
using LazyText = std::function<QString()>;

}  // namespace ms
