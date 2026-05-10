# AGBStudio Source Layout

This directory contains the public source layout for AGBStudio, a customized derivative of Bambu Studio. The project keeps the Bambu Studio source tree, integration overlays, build scripts, and public documentation in clearly separated areas so that ownership and licensing boundaries are easier to review.

AGBStudio customizations include application rebranding, installer packaging, activation and licensing integration points, updated UI text, and integration-layer changes needed to connect the open-source application shell to separately maintained proprietary services and runtime components.

## Important build notice

The contents of this public source tree are not expected to build as a complete application by themselves.

Some proprietary implementation files, service logic, activation logic, private assets, credentials, signing material, and deployment-specific configuration are intentionally not included in this repository. Those components are maintained separately and are required to assemble a production build.

The source tree is provided to document the open-source and integration portions of the work, not as a standalone redistributable build environment.

## Repository layout

- `bs-source/`  
  The Bambu Studio source tree used as the base for AGBStudio. This area may contain local modifications required by the derivative application, but it is intended to remain recognizable as the upstream Bambu Studio codebase.

- `int/`  
  Integration-layer material that connects the Bambu Studio codebase to AGBStudio-specific behavior. This includes overlays, patch files, manifests, and glue code that describe how the customized application is assembled without placing proprietary implementation details directly into the upstream source tree.

- `prop/`  
  Placeholder and organizational area for proprietary-source boundaries. In the public repository, proprietary implementation details are not included. Where present, this area may contain public-facing documentation, stubs, migration references, or non-sensitive structure used to explain how private components are integrated.

- `make/`  
  Build orchestration scripts and installer definitions. This folder describes how an assembled private build workspace is prepared, compiled, staged, and packaged. It may reference generated or private inputs that are not present in the public repository.

- `deployadmin.md`  
  Operational notes for deploying the activation/admin service when the private service implementation and database are available.

- `license.txt`  
  The GNU Affero General Public License version 3 text.

## What is included

This source-control tree is intended to include:

- Bambu Studio source code used by the derivative project.
- Public integration overlays and patch records.
- Build orchestration scripts.
- Installer script templates.
- Public documentation about source layout and deployment expectations.
- License text and other public compliance materials.

## What is not included

This repository intentionally does not include:

- Proprietary activation or licensing implementation details.
- Private service credentials or `.env` values.
- Production databases.
- Private signing certificates or keys.
- Private artwork or assets that are not intended for public redistribution.
- Generated binaries, build directories, object files, installers, or packaged releases.
- Any private source required to assemble a complete commercial build.

Because these materials are absent, a clean checkout of this repository should not be treated as a complete buildable product source tree.

## Build outputs

Generated outputs are not intended to be tracked in source control.

- `make/build/` is a generated build workspace.
- `make/BIN/` is used for staged application binaries.
- `make/SETUP/` is used for generated setup/installers.

These paths may exist on a developer or release machine, but they should be treated as generated artifacts.

## Application availability

Requests for a copy of the AGBStudio application should be sent to:

`adamga@adamgasoft.adamgallant.net`

After a request is received, instructions will be provided for how to obtain a copy of the application and what restrictions, licensing terms, or usage conditions may apply.

## Licensing and ownership notes

This layout is designed to keep open-source, integration, and proprietary concerns separated:

- Original or modified Bambu Studio code belongs in `bs-source/`.
- Integration glue, overlays, and patch records belong in `int/`.
- Proprietary implementation details are maintained outside the public repository.
- Generated outputs remain outside source control.

This separation is intended to make licensing review, source publication, and private release assembly clearer.
