#include "BootActivity.h"

#include <GfxRenderer.h>

void BootActivity::onEnter() {
  Activity::onEnter();
  renderer.clearScreen();
  renderer.displayBuffer();
}
