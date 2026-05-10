# Integration Tree

This directory contains all TREE-owned integration code and former proprietary implementation assets that are overlaid onto the Bambu Studio source tree.

## Boundaries

- `overlay/` contains source files that are intended to be overlaid onto `../bs-source` during build preparation.
- `patches/` contains patch files representing edits to Bambu Studio files that integrate the overlay and product identity.
- `manifests/` records the current modified-file state used to recreate or audit integration changes.
- `docs/` contains feature design notes and migration documentation.

## Intent

The former proprietary split tree has been retired. New TREE-specific code should live under TREE/int unless it is a direct edit to the staged Bambu Studio source under TREE/bs-source.
