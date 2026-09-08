#pragma once

// Starts a small worker that queries the camera's available presets once after
// each successful BLE connection. The actual preset list is owned by Camera.
void presetStatusStart();
