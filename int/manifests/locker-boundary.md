# Locker Boundary Manifest

Locker activation is treated as proprietary and sensitive.

## Proprietary implementation

The following implementation is owned by `TREE/prop`:

- `TREE/prop/src/locker/AGBLockerTrial.*`
- `TREE/prop/src/locker/AGBLockerActivationClient.*`
- `TREE/prop/src/locker/README.md`
- `TREE/prop/src/trial_admin/**`

These files contain fingerprinting, key normalization, activation protocol calls, local state protection, and validation behavior.

## Integration overlay

The following integration files are owned by `TREE/int`:

- `TREE/int/overlay/src/slic3r/GUI/AGBLockerTrialDialog.*`
- `TREE/int/overlay/src/slic3r/CMakeLists.txt`
- `TREE/int/overlay/src/ag/locker/README.md`

These files are limited to Bambu Studio UI/build glue and calls into the proprietary module.

## Build behavior

`TREE/make/prepare-workspace.ps1` copies `TREE/prop/src/locker` into the generated workspace at `src/ag/locker` during build preparation only. The implementation is not copied into `TREE/bs-source`.
