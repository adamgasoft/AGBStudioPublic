# Integration Tree

This directory contains the integration layer that connects the proprietary code to the Bambu Studio source tree.

## Boundaries

- `overlay/` contains source files that are intended to be overlaid onto `../bs-source` during build preparation.
- `patches/` contains patch files representing edits to Bambu Studio files that integrate the overlay and product identity.
- `manifests/` records the current modified-file state used to recreate or audit integration changes.

## Intent

This tree should contain Bambu Studio integration glue only. Clean proprietary implementation code belongs in `../prop`. Original or modified Bambu Studio source belongs in `../bs-source`.
