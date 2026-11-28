#pragma once
#include <string>

namespace f4w {

// Append-only diagnostic log in %LOCALAPPDATA%\For4er\trace.log.
// Used for startup failures that are invisible in a GUI app.
void Trace(const std::string& line);

}  // namespace f4w
