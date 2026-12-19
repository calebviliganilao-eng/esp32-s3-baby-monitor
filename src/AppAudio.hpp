#pragma once

#include "esp_err.h"

namespace AppAudio {
esp_err_t start(void (*onCryState)(bool));
}
