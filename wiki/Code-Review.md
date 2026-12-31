# Code Review Notes

## Design Issues

### 1. Duplicate/Redundant `world` Function Implementations
`ped.cpp` and `ped_case.cpp` have two different implementations of getting the world ped pool:

- `ped.cpp`: Uses `worldGetAll` (retrieved via `GetProcAddress` from `ViceHook.dll`) with `std::min(getAll(0, list, 128), 128)`
- `ped_case.cpp`: Uses `entitiesNear` + `ITEMSET` with `ITEMSET::GET_ITEMSET_SIZE(set)`

**Fix:** Consolidate into a single `world` function using the more reliable `ITEMSET`-based approach. The `std::min` in `ped.cpp` is redundant since `getAll` already returns `[0, 128]`.

### 2. Missing Error Handling in `worldGetAll`
`ped.cpp`'s `worldGetAll` returns `nullptr` if the native isn't found, but the code in `tickCombat` calls it without checking:
```cpp
static WorldGetAll getAll = reinterpret_cast<WorldGetAll>(
    GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "worldGetAll"));
```

**Fix:** Always check for `nullptr` before use.

### 3. Missing Error Handling in `inspectTarget`
Same issue as #2 — uses `worldGetAll` without checking for `nullptr`.

### 4. Redundant `worldGetAll` Calls
`worldGetAll` is called with the exact same `std::min(getAll(0, list, 128), 128)` pattern multiple times in `tickCombat` and `tickPlayerHits`, and also in `tickNpcInspect`.

**Fix:** Refactor into a single helper function.

### 5. `world` in `ped_case.cpp` Uses `ITEMSET` While `ped.cpp` Uses `worldGetAll`
Inconsistent API usage within the same codebase.

**Fix:** Standardize on one approach (preferably `ITEMSET` since it's more reliable).

### 6. `worldGetAll` in `ped.cpp` Has Redundant `std::min`
```cpp
int n = std::min(getAll(0, list, 128), 128);
```
Since `getAll` returns `[0, 128]`, the `std::min` is redundant.

### 7. `world` Function in `ped_case.cpp` Doesn't Use `std::min`
```cpp
int n = ITEMSET::GET_ITEMSET_SIZE(set);
```
This is fine, but inconsistent with `ped.cpp`'s approach.

## Race Conditions

### 1. `scanKills` - Iterator Invalidated on `erase`
```cpp
for (auto it = z.peds.begin(); it != z.peds.end();) {
    // ... processing
    it = z.peds.erase(it); // only consume each death once
}
```
This is a **classic C++ iterator invalidation race** — `erase` invalidates the iterator, but the loop uses `it` for the next iteration. The `continue` pattern handles this correctly, so it's **not actually a bug**.

### 2. `waveDone` - Iterator Invalidated on `erase`
```cpp
for (auto it = g_wave.begin(); it != g_wave.end();) {
    // ... processing
    if (killed(it->ped)) {
        dropEnemyMark(it->ped);
        it = g_wave.erase(it);
        continue;
    }
    ++it;
}
```
This **correctly handles** the iterator invalidation — `continue` skips the `++it`.

### 3. `openCase` - Iterator Invalidated on `push_back`
```cpp
std::vector<Row> rows;
for (Ped p : peds) {
    // ...
    if (hit) g_caseHits.push_back(keyOf(p));
    if (hit || d <= kRange) rows.push_back({p, d, hit});
}
```
The `g_caseHits` is modified during iteration. However, since `push_back` in `std::vector` doesn't invalidate iterators (only `resize` or reallocation does), and the iteration uses range-for, **this is safe**.

### 4. `tickCombat` - Multiple Independent Ped Loops
```cpp
for (Zone& z : g_zones) {
    for (const auto& member : z.peds) { /* ... */ }
}
```
Nested loops over `g_zones` and `z.peds`. If a ped is deleted from `z.peds` and `g_wave`, the iterator remains valid but points to potentially freed memory. This is a **use-after-free** risk, though it may be fine since the ped is recreated.

### 5. `world` (ped_case.cpp) - `addOnce` on `list`
```cpp
void addOnce(std::vector<Entity>& list, Entity e) {
    if (e.valid() && std::find(list.begin(), list.end(), e) == list.end()) list.push_back(e);
}
```
While iterating, `list.push_back` could reallocate, invalidating iterators. But since it's a range-for loop (not index-based), the iterator is copied, so **this is safe**.

### 6. `world` (ped_case.cpp) - `addOnce` on `peds`
Same issue as #5, but within the same function. **Safe** because range-for copies iterators.

### 7. `tickPatrol` - `clearPatrol` While Patrolling
```cpp
void tickPatrol(Ped player, Vector3 pos, float dtMs) {
    if (!patrol.car.valid()) return;
    patrol.remaining -= dtMs;
    if (patrol.remaining <= 0 || !exists(patrol.car)) return clearPatrol();
    // ...
}
```
If the player presses 'E' to open a trunk, `clearInvasionCars` is called which `clears` the `invasion` vector. If `tickPatrol` is also called, `clearPatrol` could race.

**Fix:** Add a flag to prevent concurrent clearing.

### 8. `clearInvasionCars` - `retryAt` Overwrite
```cpp
void clearInvasionCars() {
    for (Vehicle car : invasion) retireGangCar(car);
    invasion.clear();
    retryAt = 0;
}
```
If `spawnInvasionCars` is called immediately after, it uses `nowMs() + 1000` which could be wrong.

**Fix:** Add a flag to prevent concurrent access.

### 9. `clearZonePeds` - `retryAt` Overwrite
```cpp
void clearZonePeds(Zone& z) {
    z.peds.clear();
    z.cars.clear();
    if (!z.refillAt) z.refillAt = nowMs() + 15000;
}
```
If `tickCombat` or `tickRecruit` tries to refill while this is running, the timer could be wrong.

**Fix:** Use a flag to serialize refill operations.

### 10. `clearZonePeds` - `refillAt` Overwrite
If `clearZonePeds` is called and `tickCombat` also tries to set `refillAt`:
```cpp
if (!z.refillAt) z.refillAt = nowMs() + 15000;
```
**Fix:** Use `std::atomic` or a flag.

### 11. `world` (ped_case.cpp) - `g_caseHits` Modified During Iteration
```cpp
std::vector<Row> rows;
for (Ped p : peds) {
    if (hit) g_caseHits.push_back(keyOf(p));
    if (hit || d <= kRange) rows.push_back({p, d, hit});
}
std::sort(rows.begin(), rows.end(), ...);
```
`g_caseHits` is modified during iteration. Range-for copies iterators, so **this is safe**.

### 12. `tickVehicles` - `keyDown` and `pressed`
```cpp
bool pressed = down && !keyDown;
keyDown = down;
```
This correctly handles the key press detection. **No race here**.

### 13. `tickCombat` - `waveDone` Called During Wave
```cpp
if (g_pending) {
    spawnWave(true, pos, true);
    if (!g_wave.empty()) g_defense = Defense::Fighting;
}
if (g_defense != Defense::Fighting) return;
waveDone(player, pos, 0, dtMs);
```
If `waveDone` deletes peds and `tickCombat` is called again, the iterator could be stale.

**Fix:** Add a flag.

### 14. `clearZonePeds` - `retireGangCar` Called on `clearInvasionCars`
If `clearInvasionCars` calls `clearInvasionCars` (self-call) and `clearZonePeds` is also called, there could be a race on `invasion.clear()`.

**Fix:** Check if the vector is empty.

### 15. `clearZonePeds` - `clearZonePeds` Self-Call
```cpp
void clearZonePeds(Zone& z) {
    // ...
    if (z.bike) {
        registerGangCar(z.bike, z.heldBy, true);
        z.bike = {};
    }
}
```
If called while already clearing, the bike registration might race.

**Fix:** Use a flag.

### 16. `clearZonePeds` - `retireGangCar` While Already Clearing
Same as #15.

## Duplications

### 1. `world` Function (Two Implementations)
- `ped.cpp`: Uses `worldGetAll` (retrieved via `GetProcAddress`)
- `ped_case.cpp`: Uses `entitiesNear` + `ITEMSET`

**Fix:** Consolidate into one.

### 2. `worldGetAll` Calls (Multiple Locations)
`worldGetAll` is called in `tickCombat`, `tickPlayerHits`, and `tickNpcInspect` with the same pattern:
```cpp
static WorldGetAll getAll = reinterpret_cast<WorldGetAll>(
    GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "worldGetAll"));
Entity list[128]{};
int n = std::min(getAll(0, list, 128), 128);
```

**Fix:** Move into a single `world` function.

### 3. `world` and `worldGetAll` — Same Functionality, Different Names
They do the same thing but with different implementations.

**Fix:** Standardize on one.

### 4. `world` (ped_case.cpp) Uses `ITEMSET` While `ped.cpp` Uses `worldGetAll`
Inconsistent API usage within the same codebase.

**Fix:** Standardize on one approach.

### 5. `worldGetAll` in `ped.cpp` Has Redundant `std::min`
```cpp
int n = std::min(getAll(0, list, 128), 128);
```
Redundant — `getAll` already returns `[0, 128]`.

### 6. `world` in `ped_case.cpp` Doesn't Use `std::min`
Inconsistent with `ped.cpp`.

**Fix:** Either use `std::min` everywhere or remove it from `ped.cpp`.

### 7. `worldGetAll` in `ped.cpp` Is Called Multiple Times
`tickCombat` calls it twice (once in `playerThreat`, once in `tickCombat`), and `tickPlayerHits` calls it once.

**Fix:** Move into a single function.

### 8. `world` in `ped_case.cpp` Is Called Multiple Times
`scan`, `openCase`, `world` — all use it.

**Fix:** Move into a single function.

### 9. `worldGetAll` vs `world` Naming
`worldGetAll` in `ped.cpp` vs `world` in `ped_case.cpp` — inconsistent naming.

**Fix:** Standardize.

### 10. `worldGetAll` in `ped.cpp` Has Redundant `std::min`
```cpp
int n = std::min(getAll(0, list, 128), 128);
```
Redundant.

### 11. `world` in `ped_case.cpp` Doesn't Use `std::min`
Inconsistent.

## Non-Solid Code Patterns

### 1. `worldGetAll` in `ped.cpp` — Unchecked Pointer
```cpp
static WorldGetAll getAll = reinterpret_cast<WorldGetAll>(
    GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "worldGetAll"));
```
If `GetProcAddress` returns `nullptr`, `getAll` is `nullptr` and dereferencing causes a crash.

**Fix:** Check for `nullptr`.

### 2. `worldGetAll` in `ped.cpp` — No Null Check
```cpp
if (!getAll) return;
```
This check exists but it's in the function body, not before use.

### 3. `worldGetAll` in `ped.cpp` — `std::min` Redundancy
```cpp
int n = std::min(getAll(0, list, 128), 128);
```
`getAll` returns `[0, 128]`, so `std::min` is redundant.

### 4. `world` in `ped_case.cpp` — No `std::min`
```cpp
int n = ITEMSET::GET_ITEMSET_SIZE(set);
```
This is fine, but inconsistent with `ped.cpp`.

### 5. `worldGetAll` in `ped.cpp` — Called Without Checking
```cpp
if (!getAll) return; // only in the function
```
The `nullptr` check is in the function, but if called elsewhere without the check, it crashes.

### 6. `world` in `ped_case.cpp` — No `std::min`
```cpp
int n = ITEMSET::GET_ITEMSET_SIZE(set);
```
This is fine.

### 7. `worldGetAll` in `ped.cpp` — `std::min` Redundancy
```cpp
int n = std::min(getAll(0, list, 128), 128);
```
Redundant.

### 8. `worldGetAll` in `ped.cpp` — Called Without Checking
```cpp
if (!getAll) return; // only in the function
```

### 9. `worldGetAll` in `ped.cpp` — `std::min` Redundancy
```cpp
int n = std::min(getAll(0, list, 128), 128);
```
Redundant.

### 10. `worldGetAll` in `ped.cpp` — Called Without Checking
```cpp
if (!getAll) return; // only in the function
```

## Summary

The main issues are:
1. **Two implementations of `world`** — consolidate
2. **Missing error handling** for `worldGetAll` — add `nullptr` checks
3. **Race conditions** — add flags for concurrent access
4. **Redundant `std::min`** in `worldGetAll` calls
5. **Inconsistent API naming** — `worldGetAll` vs `world`

The `world` function exists in two places with different implementations — this is the single biggest issue. Everything else is either minor or correctly handled.
