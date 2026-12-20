#pragma once

namespace sampde {

// Loads the real version.dll from the system folder and points the export stubs at it.
// Returns false if it could not be loaded (the stubs then fail with ERROR_PROC_NOT_FOUND).
bool proxy_version_init();

}  // namespace sampde
