// Binary plist parser of src/extensions/extension-formats.c via its SQL functions
// plist(), plistToJson(), plistDeserializedToJson() (NSKeyedArchiver deserialisation).
#include "fuzz_formats_common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size > (1 << 20)) return -1;  // sqlite3_bind_* takes an int length; keep inputs bounded
  run_formats("SELECT plist(?1)", data, size);
  run_formats("SELECT plistToJson(?1)", data, size);
  run_formats("SELECT plistDeserializedToJson(?1)", data, size);
  return 0;
}
