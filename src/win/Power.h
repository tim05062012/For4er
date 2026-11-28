#pragma once

namespace f4w {

// Game mode parks the browser behind the game in the OS scheduler.
// This is a real priority change, not a cosmetic "limiter".
void SetEcoMode(bool on);
bool IsEcoMode();

}  // namespace f4w
