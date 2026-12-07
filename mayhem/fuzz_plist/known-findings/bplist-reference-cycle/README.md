# Binary plist: unbounded recursion on an array or dictionary that references itself

- **Where:** `src/extensions/extension-formats.c`, `readArray()` line 243 / `readDictionary()` line 266 ->
  `readObject()` -> `createObject()` line 186.
- **Cause:** object references are followed recursively with no depth limit and no cycle check. An array (or
  dictionary) whose element reference points back to itself, directly or through other containers, recurses
  until the stack is gone; each level also `malloc`s a new object, so Mayhem files it as uncontrolled
  resource consumption with the first frame in `createObject()`.
- **Reach:** `SELECT plist(x)` / `plistToJson(x)` / `plistDeserializedToJson(x)` on such a bplist.
- **Impact:** stack exhaustion (crash) of DB4S when the cell is displayed.
- **Fix:** keep a recursion depth (or a per-object "being read" flag) in `CONFIG` and return
  `ERROR_INVALID_REFERENCE` on a cycle or past a fixed depth.
- **Reproducer:** `self-ref-array.bplist` (43 bytes: one array object `A1 00` whose only element is object 0);
  ASan: stack-overflow.
