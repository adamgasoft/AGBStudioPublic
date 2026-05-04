# Build Orchestration

Scripts in this folder prepare and build the segregated tree.

## Scripts

- `prepare-workspace.ps1`  
  Copies `../bs-source` into `make/build/workspace` and overlays `../int/overlay`.

- `build.ps1`  
  Configures and builds the application with CMake/Ninja. Outputs are copied into `make/BIN`.

- `build-installer.ps1`  
  Stages files from `make/BIN` and `make/build/workspace/resources`, then invokes Inno Setup. Setup files are written to `make/SETUP`.

## Generated directories

- `build/` generated build workspace and CMake directory.
- `BIN/` compiled runtime binaries.
- `SETUP/` generated installer files.

These are ignored by git.
