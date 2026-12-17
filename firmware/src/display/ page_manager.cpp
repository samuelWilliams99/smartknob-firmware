#include "page_manager.h"

// LVGL page lifecycle implementation: owns each page object and switches
// between the active page while keeping UI access serialized.
