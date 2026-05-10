We need to extend the current cut capability in bambu studio to preserve color/texture so that pre-painted models/user painted models retain their painting, and that imported models don't loose their color information after the cut is complete... you need to investigate thoroughly how to do this most effectively based on the existing codebase, to minimize cascading impacts to other code.

Goals:
-preserve color info after cut on both objects
-automatically select color for both new faces from the resultant cut and apply
-isolate all code changes, etc, into the new colorcut folder and update necessary project references to minimize changes to the existing code.
-build new test version of bambu studio for manual validation, testing, and call it bambustudio-colorcut.

## Executive Summary

The objective is to add a new color-preserving cut pipeline that keeps multicolor and textured appearance data intact when a model is cut. The current Bambu Studio cut feature preserves geometry, volume config, and volume material assignment, but it does not preserve per-triangle MMU paint, imported OBJ texture information, or standard 3MF triangle color bindings through topology-changing cut operations. The existing MCUT integration is the most promising backend for richer mesh cutting capabilities, but the current wrapper only transports raw geometry and loses all appearance metadata.

The recommended direction is to introduce a new color-aware cut subsystem under `src/colorcut` that sits between the existing cut UI workflow and the low-level geometry backend. This subsystem should centralize three responsibilities: extracting appearance data from the current model, executing a cut using a backend that can support richer mesh operations, and remapping appearance data onto the resulting meshes. Based on the decisions captured below, the feature scope explicitly includes both multicolor-painted meshes and textured meshes, with standard 3MF triangle color preservation included as a planned and delivered part of the work rather than an optional follow-up.

To minimize cascading impacts, the new code should live primarily in `src/colorcut`, with small adapter changes in the existing cut entrypoints so the current cut tool can delegate into the new subsystem. The project should treat geometry cutting and appearance remapping as separate phases, because this isolates complexity and makes the behavior testable. The plan should preserve clean separation from the existing model wherever possible, prefer warnings over silent degradation for unsupported cases, support both legacy and MCUT-backed geometry paths when practical, and ultimately produce a separate validation build named `bambustudio-colorcut` that can coexist with stock Bambu Studio.

## Codebase Analysis

### 1. Current cut entrypoint and geometry path

The user-facing cut feature is registered through the Cut gizmo in `src/slic3r/GUI/Gizmos/GLGizmosManager.cpp`, which instantiates `GLGizmoAdvancedCut`. The operational entrypoint is `GLGizmoAdvancedCut::perform_cut` in `src/slic3r/GUI/Gizmos/GLGizmoAdvancedCut.cpp`.

From there, the workflow goes through `Cut` in `src/libslic3r/CutUtils.hpp` and `src/libslic3r/CutUtils.cpp`. The planar cut flow ultimately reaches `process_volume_cut`, which uses `TriangleMeshSlicer::cut_mesh`. For arbitrary cut plane orientation, the code rotates/translates the mesh into a horizontal cutting frame and then still uses the slicer-based cut implementation.

This matters because the current cut implementation is primarily a geometric split workflow. It was not designed around preserving imported appearance attributes that need triangle correspondence or UV interpolation.

### 2. What appearance data currently exists in the model

The durable appearance-related data that currently lives on `ModelVolume` is in `src/libslic3r/Model.hpp`.

Important fields already in the model:
- `m_material_id` and `ModelMaterial` linkage for volume-level material identity.
- `config` for volume-level print configuration, including extruder assignment.
- `mmu_segmentation_facets` for per-triangle multicolor/MMU paint.
- `supported_facets`, `seam_facets`, and `fuzzy_skin_facets` for other per-triangle annotations.

Important data that does not currently live durably on `ModelVolume`:
- OBJ UV coordinates and PNG texture bindings.
- Standard 3MF triangle color bindings.
- A generic per-vertex or per-triangle appearance attribute store that survives topology edits.

This is the core architectural constraint. The model already has one durable triangle-annotation system, `mmu_segmentation_facets`, but textured OBJ and standard 3MF color binding data are still either import-side or export-side sidecar data.

### 3. How imported OBJ colors and textures are handled today

OBJ parsing is handled through `src/libslic3r/Format/objparser.*` and `src/libslic3r/Format/OBJ.*`.

Current import behavior:
- Vertex colors are parsed from OBJ vertex records.
- Face colors are derived from MTL material assignments.
- UVs are parsed and stored in `ObjInfo.uvs`.
- Texture image references are parsed into `ObjInfo.uv_map_pngs` and `ObjInfo.has_uv_png`.

However, only the color workflows are actually converted into durable model state. `Model::obj_import_color_deal` in `src/libslic3r/Model.cpp` converts imported vertex-color or face-color data into `mmu_segmentation_facets` on the resulting `ModelVolume`s.

The textured OBJ path is not currently completed. There is an explicit commented-out branch indicating that OBJ+PNG import support is still under development. That means textured appearance is presently parser-visible but not model-persistent.

Practical consequence: for imported OBJ assets, the only color information we can reliably preserve through cut in the current model is the data that has already been converted into `mmu_segmentation_facets` or volume-level extruder/material assignment.

### 4. How standard 3MF color data is handled today

The 3MF path introduces an additional representation: `TriangleColor` and `VolumeColorInfo` in `src/libslic3r/Format/OBJ.hpp`, reused by the 3MF pipeline.

During 3MF load in `src/libslic3r/Format/bbs_3mf.cpp`, triangle color bindings are collected into a `VolumeColorInfoMap` keyed by `volume->id().id`. This data can be returned from the importer, and later utilities can reconstruct color information from it.

But this data is not stored directly on `ModelVolume`. That means geometry-changing operations like cut do not automatically have access to a durable, canonical triangle-color binding store unless we explicitly carry that sidecar data forward.

Practical consequence: if we want cut preservation for standard 3MF triangle colors, we either need to:
- promote this data into first-class model storage, or
- build a stable external attribute repository keyed to volume identity and keep it synchronized through geometry edits.

The first option is cleaner for long-term maintainability.

### 5. What the current cut path preserves and what it drops

`add_cut_volume` in `src/libslic3r/CutUtils.cpp` preserves:
- new mesh geometry
- volume name
- volume config
- volume material assignment
- cut metadata

It does not preserve or rebuild:
- `mmu_segmentation_facets`
- support/seam/fuzzy triangle annotations
- standard 3MF `VolumeColorInfo`
- OBJ UVs or texture bindings

This is consistent with the `ModelVolume` constructor used when a new mesh is supplied: when topology changes, the new volume intentionally starts with empty facet annotation sets unless some separate logic repopulates them.

So there is no hidden preservation behavior to leverage here. A color-preserving cut must explicitly remap or regenerate its appearance annotations after the geometry cut.

### 6. What MCUT currently offers and what is missing

MCUT is vendored under `src/mcut` and already wrapped in `src/libslic3r/MeshBoolean.*`. The wrapper exposes boolean operations such as `UNION`, `A_NOT_B`, `B_NOT_A`, and `INTERSECTION`.

The important point is that the current `McutMesh` representation stores only:
- vertex coordinates
- face indices
- face sizes

It does not store:
- UVs
- normals
- material IDs
- source triangle provenance
- MMU segmentation bindings
- any per-face or per-vertex appearance attribute

This means MCUT can already provide the geometric foundation for richer cutting, but not color preservation by itself. An MCUT-based cut pipeline needs a second layer that transports or reconstructs appearance attributes.

### 7. Recommended architecture for `src/colorcut`

The new `src/colorcut` subsystem should isolate the new behavior behind a narrow adapter API so the existing cut UI does not become the place where appearance logic is implemented.

Suggested responsibilities:

1. `ColorCutAppearanceModel`
	A normalized in-memory representation of color/material/texture attributes for a source `ModelVolume`.

2. `ColorCutGeometryAdapter`
	A backend abstraction that can execute the actual cut. Initially this may wrap the current slicer-based plane cut or a new MCUT-based cutter. The interface should make the geometry backend replaceable.

3. `ColorCutAttributeTransfer`
	Logic to map source appearance onto output meshes. This is the most important new capability.

4. `ColorCutCoordinator`
	The orchestration layer called by the existing cut workflow. It should extract appearance, run the cut, reconstruct result volumes, and re-apply attributes.

This structure allows us to keep almost all new complexity under `src/colorcut`, with only a delegation hook added to the current cut execution path.

### 8. Suggested implementation order

Phase 1: preserve existing MMU-painted and imported color workflows.

This is the lowest-risk version because `mmu_segmentation_facets` already exists as persistent model state. The goal would be:
- cut the volume geometry
- map old source triangles to new output triangles where possible
- assign inherited MMU paint to retained and split triangles
- define a deterministic rule for new cap faces

Possible cap-face policy options:
- inherit the dominant adjacent filament/color from the side being kept
- use the object or volume extruder as fallback
- allow a user-configurable policy later

Phase 2: preserve standard 3MF triangle colors.

This likely requires promoting `VolumeColorInfo`-like data into model-persistent storage or adding a durable attribute map owned by `ModelVolume`.

Phase 3: support textured OBJ or textured meshes.

This is the most complex phase because it requires:
- persistent UV storage in the model
- interpolation of UVs for newly created cut-edge vertices
- a policy for cap-face UV generation or cap material assignment

The texture case should not be attempted first, but it is still in committed scope. The safest order is to build the attribute transfer layer on MMU paint first, then standard 3MF triangle colors, then textured meshes, while keeping the abstractions broad enough that the texture work does not require a rewrite of earlier phases.

### 9. Constraints and expected impact

To minimize code churn, the plan should avoid rewriting the existing `GLGizmoAdvancedCut` behavior in place. Instead:
- keep the current UI and cut options intact
- add a delegation point for a color-aware cut path
- preserve fallback to the current cut logic when color preservation is not needed or when unsupported geometry/attribute combinations are detected, but surface a warning when color or texture preservation cannot be guaranteed

This reduces risk and gives a controlled rollout path.

The new build target name `bambustudio-colorcut` should be treated as a separate validation build that can coexist with a stock Bambu Studio install. That means output naming alone is not enough. The packaging and application identity work should be planned as part of the later validation and delivery stages, after the cut pipeline is stable enough for manual testing.

## Clarifying Questions And Suggestions

### Clarifying questions

1. Is the first required shipping scope limited to preserving existing MMU paint and imported OBJ color clustering, or must the first version also preserve textured OBJ/PNG appearance?
A) Both

2. For newly created cap faces on the cut surface, what is the desired default behavior?
	Options include inheriting the dominant adjacent color, using the active object/volume extruder, duplicating side-specific color for each half, or exposing a UI choice.
A) inherit dominant adjacent

3. Is support for standard 3MF triangle color bindings a must-have for the first milestone, or can it follow after MMU-painted model preservation is working?
A) As long as it is included/planned and delivered

4. Are we comfortable adding new persistent appearance fields to `ModelVolume`, or do we want to keep all non-legacy color/texture state external to the core model for now?
A) External, clean seperation is the rule where possible

5. Do we want the first implementation to be MCUT-only, or should the system support both a legacy plane-cut backend and a new MCUT backend behind the same `colorcut` abstraction?
A) if possible, do both

6. Should unsupported cases fail hard, silently fall back to the existing cut logic, or show a warning that color/texture preservation is not available for that asset type yet?
A) Warning 

7. For the renamed validation build `bambustudio-colorcut`, do we want only branding/output-name changes, or a fully separate app identifier/package artifact so it can coexist with an existing Bambu Studio install?
a) coexist

### Suggestions

1. Start with a narrow milestone: preserve `mmu_segmentation_facets` across planar cuts for single-volume model parts. This is the smallest slice that exercises the full attribute-remapping problem on durable model data.

2. Add a colorcut-side diagnostic mode early. For each cut result, log how many source triangles mapped directly, how many were split, how many cap faces were synthesized, and how many faces fell back to default color policy. That will make debugging vastly easier.

Comment: Do it.

3. Introduce a canonical color attribute abstraction in `src/colorcut` before choosing the final persistence model. This lets the transfer logic be written once and adapted later for MMU paint, 3MF triangle colors, and UV textures.

Comment: As long as the abstraction is robust and doesn't have to constantly be updated.

4. Treat textured meshes as a separate track from multicolor-painted meshes. They share some plumbing, but UV interpolation and texture-cap generation are materially harder than color inheritance.

Comment: Yes, as long as both are delivered.

5. Keep the existing cut tool functional as a fallback path during development. That will reduce regression risk and make it easier to compare output behavior during manual validation.

Comment: Yes

6. Once the first pass is implemented, add a small set of reproducible manual test assets:
- a single-color object
- an MMU-painted object
- an imported OBJ with vertex colors
- an imported OBJ with MTL face colors
- a standard 3MF with triangle colors
- a textured OBJ once that path is active

These should be the baseline validation set before broader rollout.

Comment: Makes sense, do it.

## Technical Architecture

### Architecture goals

- Keep most new code in `src/colorcut`.
- Avoid invasive rewrites of the current cut UI and `libslic3r` cut path.
- Support both legacy plane-cut execution and a new MCUT-backed execution path behind one abstraction where practical.
- Keep appearance preservation logic independent from the raw geometry backend.
- Preserve a clean separation from core model code where possible, while still allowing small integration points when required.

### Proposed modules under `src/colorcut`

#### 1. `ColorCutTypes`

Shared structures for the new subsystem.

Suggested contents:
- `ColorCutRequest`
- `ColorCutResult`
- `ColorCutObjectResult`
- `ColorCutVolumeResult`
- `ColorCutWarning`
- `ColorCutCapabilities`
- `ColorCutMode`
- `ColorAssignmentPolicy`

Purpose:
- Define the stable interface between the UI adapter, geometry adapter, and attribute transfer code.
- Avoid leaking MCUT-specific or legacy-cut-specific details into the upper layers.

#### 2. `ColorCutAppearanceSnapshot`

Normalized, backend-agnostic appearance capture for a source `ModelVolume`.

Suggested responsibilities:
- Read durable appearance state from `ModelVolume`.
- Capture volume-level material/config identity.
- Capture `mmu_segmentation_facets` in a normalized per-triangle representation.
- Capture external sidecar color data when available, including standard 3MF triangle colors.
- Define a future extension point for UV and texture bindings.

Suggested data model:
- `VolumeAppearanceSnapshot`
- `TriangleAppearanceRecord`
- `CutSurfaceAppearancePolicy`
- `TextureBindingSnapshot`

Important rule:
- The snapshot layer should be the only place that knows how to read appearance information out of legacy model structures and sidecar sources.

#### 3. `ColorCutAttributeRepository`

External storage and lookup for appearance metadata that is not yet a first-class `ModelVolume` field.

Suggested responsibilities:
- Maintain per-volume sidecar appearance data keyed by stable volume identifiers.
- Provide import/export helpers for 3MF triangle colors and future texture state.
- Decouple new appearance preservation from immediate `ModelVolume` schema expansion.

Reason for existence:
- Your preference is to keep a clean separation from `ModelVolume` where possible.
- This repository is the cleanest way to honor that while still making the data durable enough for cut processing.

#### 4. `ColorCutGeometryBackend`

Backend abstraction for geometry cutting.

Suggested interface:
- `LegacyPlaneCutBackend`
- `McutCutBackend`
- `IColorCutGeometryBackend`

Responsibilities:
- Accept a normalized source mesh plus cut definition.
- Return output meshes plus provenance data describing how output triangles relate to input triangles.
- Report backend capability flags such as `supports_textured_transfer`, `supports_arbitrary_mesh_cut`, and `supports_cap_surface_provenance`.

Important requirement:
- MCUT should not be treated as the appearance-preserving solution by itself.
- The backend interface must return enough provenance for the attribute transfer layer to do its work.

#### 5. `ColorCutProvenance`

Intermediate mapping structures that describe where output triangles came from.

Suggested responsibilities:
- Track one-to-one inherited triangles.
- Track split triangles derived from a single source triangle.
- Track synthesized cap faces.
- Track side ownership for upper/lower result meshes.
- Provide enough information for color inheritance and future UV interpolation.

This is likely the most important technical layer in the entire design.

Without reliable provenance, the system cannot preserve:
- MMU-painted facets
- standard 3MF triangle colors
- textured UV mapping on split geometry

#### 6. `ColorCutAttributeTransfer`

Appearance remapping engine.

Suggested responsibilities:
- Apply material/config identity to new volumes.
- Transfer MMU facet annotations using provenance.
- Transfer standard 3MF triangle color bindings using provenance.
- Interpolate UVs and texture bindings for split triangles once the texture path is enabled.
- Assign appearance to newly synthesized cap faces using the selected cut-surface policy.

Suggested strategy by attribute type:
- Volume config/material: direct copy.
- MMU segmentation: triangle inheritance plus cap policy.
- 3MF triangle colors: triangle inheritance plus cap policy.
- Textures: edge interpolation for new vertices, explicit cap-face rule.

#### 7. `ColorCutCoordinator`

Top-level orchestration layer called from the existing cut flow.

Suggested responsibilities:
- Inspect the selected object and determine whether color-aware cut handling should activate.
- Build appearance snapshots.
- Select legacy or MCUT backend based on request and capability.
- Execute geometry cut.
- Invoke attribute transfer.
- Construct new `ModelObject` and `ModelVolume` outputs.
- Collect warnings for unsupported or partially preserved cases.

This should be the primary integration point used by the existing cut tool.

#### 8. `ColorCutDiagnostics`

Structured logging and validation helpers.

Suggested responsibilities:
- Emit counts for inherited, split, and cap triangles.
- Emit counts for transferred, defaulted, and failed attribute assignments.
- Surface mismatch warnings when output triangle counts cannot be reconciled with expected provenance.
- Provide optional validation routines for debug builds.

This should be implemented early because it will reduce debugging time significantly.

### Proposed file layout under `src/colorcut`

The goal of this layout is to keep the new subsystem modular, testable, and mostly self-contained.

#### Core types and orchestration

- `src/colorcut/ColorCutTypes.hpp`
	Primary declarations for shared enums and POD-style request/result structures.
	Suggested types:
	- `ColorCutMode`
	- `ColorAssignmentPolicy`
	- `ColorCutWarningCode`
	- `ColorCutWarning`
	- `ColorCutCapabilities`
	- `ColorCutRequest`
	- `ColorCutResult`
	- `ColorCutObjectResult`
	- `ColorCutVolumeResult`

- `src/colorcut/ColorCutCoordinator.hpp`
	Public façade used by the existing cut path.
	Suggested class:
	- `class ColorCutCoordinator`

- `src/colorcut/ColorCutCoordinator.cpp`
	Orchestrates snapshot extraction, backend selection, geometry execution, attribute transfer, warning collection, and result construction.

#### Appearance capture and repository

- `src/colorcut/ColorCutAppearanceTypes.hpp`
	Canonical appearance-side data structures.
	Suggested types:
	- `struct TriangleAppearanceRecord`
	- `struct TextureBindingSnapshot`
	- `struct VolumeAppearanceSnapshot`
	- `struct ObjectAppearanceSnapshot`
	- `struct CutSurfaceAppearancePolicy`

- `src/colorcut/ColorCutAppearanceSnapshot.hpp`
	Suggested class:
	- `class ColorCutAppearanceSnapshotBuilder`

- `src/colorcut/ColorCutAppearanceSnapshot.cpp`
	Builds normalized appearance snapshots from `ModelObject`, `ModelVolume`, and repository-side data.

- `src/colorcut/ColorCutAttributeRepository.hpp`
	Suggested classes and types:
	- `struct ExternalVolumeColorData`
	- `struct ExternalTextureData`
	- `class ColorCutAttributeRepository`

- `src/colorcut/ColorCutAttributeRepository.cpp`
	Stores and retrieves sidecar appearance data keyed by model/volume identity.

- `src/colorcut/ColorCutRepositoryBridge.hpp`
	Adapter helpers for importer/exporter integration.
	Suggested namespace or class:
	- `namespace ColorCutRepositoryBridge`

- `src/colorcut/ColorCutRepositoryBridge.cpp`
	Moves 3MF color data and future texture data into and out of `ColorCutAttributeRepository`.

#### Geometry backend layer

- `src/colorcut/ColorCutGeometryBackend.hpp`
	Suggested interface and base types:
	- `class IColorCutGeometryBackend`
	- `struct GeometryCutInput`
	- `struct GeometryCutOutput`

- `src/colorcut/ColorCutLegacyPlaneBackend.hpp`
	Suggested class:
	- `class ColorCutLegacyPlaneBackend : public IColorCutGeometryBackend`

- `src/colorcut/ColorCutLegacyPlaneBackend.cpp`
	Wraps the current plane cut flow and converts its output into the normalized geometry result format.

- `src/colorcut/ColorCutMcutBackend.hpp`
	Suggested class:
	- `class ColorCutMcutBackend : public IColorCutGeometryBackend`

- `src/colorcut/ColorCutMcutBackend.cpp`
	Wraps a new MCUT-driven cut path and emits normalized geometry results plus provenance.

#### Provenance and transfer

- `src/colorcut/ColorCutProvenance.hpp`
	Suggested types:
	- `enum class ProvenanceTriangleKind`
	- `enum class ProvenanceSide`
	- `struct SourceTriangleRef`
	- `struct SplitVertexSource`
	- `struct OutputTriangleProvenance`
	- `struct VolumeCutProvenance`

- `src/colorcut/ColorCutProvenance.cpp`
	Shared provenance construction helpers that are not backend-specific.

- `src/colorcut/ColorCutAttributeTransfer.hpp`
	Suggested class:
	- `class ColorCutAttributeTransfer`

- `src/colorcut/ColorCutAttributeTransfer.cpp`
	Applies material/config, MMU paint, 3MF triangle color bindings, and future UV/texture data onto cut outputs.

- `src/colorcut/ColorCutVolumeBuilder.hpp`
	Suggested class:
	- `class ColorCutVolumeBuilder`

- `src/colorcut/ColorCutVolumeBuilder.cpp`
	Constructs output `ModelObject` and `ModelVolume` instances from geometry outputs and transferred appearance.

#### Diagnostics and validation

- `src/colorcut/ColorCutDiagnostics.hpp`
	Suggested types:
	- `struct ColorCutDiagnosticStats`
	- `class ColorCutDiagnostics`

- `src/colorcut/ColorCutDiagnostics.cpp`
	Emits trace/debug output and internal validation checks.

- `src/colorcut/ColorCutValidation.hpp`
	Suggested class or namespace:
	- `namespace ColorCutValidation`

- `src/colorcut/ColorCutValidation.cpp`
	Optional internal consistency checks for provenance and attribute transfer.

#### Optional test and sample support files

- `src/colorcut/ColorCutTestAssets.md`
	Human-readable description of baseline manual validation assets.

- `src/colorcut/ColorCutNotes.md`
	Optional implementation notes if needed during development.

### Proposed class responsibilities by file

#### `ColorCutCoordinator`

Entry point from the cut workflow.

Public method suggestion:
- `std::optional<ColorCutResult> execute(const ColorCutRequest& request);`

Responsibilities:
- decide whether color-aware handling is applicable
- choose legacy backend or MCUT backend
- invoke snapshot builder, transfer layer, and volume builder
- return warnings and diagnostics in one result object

#### `ColorCutAppearanceSnapshotBuilder`

Public method suggestion:
- `ObjectAppearanceSnapshot build(const ModelObject& object, const ColorCutAttributeRepository* repository) const;`

Responsibilities:
- read current model appearance state
- merge in repository-backed 3MF or texture sidecar state
- normalize into backend-agnostic triangle-level records

#### `ColorCutAttributeRepository`

Public method suggestions:
- `void register_volume_color_data(int volume_id, ExternalVolumeColorData data);`
- `std::optional<ExternalVolumeColorData> get_volume_color_data(int volume_id) const;`
- `void register_texture_data(int volume_id, ExternalTextureData data);`
- `std::optional<ExternalTextureData> get_texture_data(int volume_id) const;`

Responsibilities:
- serve as the clean-separation store for appearance data that is not currently native to `ModelVolume`

#### `IColorCutGeometryBackend`

Public method suggestions:
- `virtual GeometryCutOutput cut(const GeometryCutInput& input) = 0;`
- `virtual ColorCutCapabilities capabilities() const = 0;`

Responsibilities:
- abstract away the geometry engine details
- guarantee normalized output and provenance contracts to the upper layers

#### `ColorCutAttributeTransfer`

Public method suggestion:
- `void apply(const ObjectAppearanceSnapshot& source_appearance, GeometryCutOutput& geometry_output, const ColorCutRequest& request) const;`

Responsibilities:
- remap triangle-level appearance
- resolve cut-surface color policy
- apply warning-based fallback behavior

#### `ColorCutVolumeBuilder`

Public method suggestion:
- `ColorCutObjectResult build(const GeometryCutOutput& geometry_output, const ModelObject& source_object) const;`

Responsibilities:
- create new `ModelObject` and `ModelVolume` outputs
- preserve material/config identity
- keep legacy model-building logic in one place rather than scattering it across the coordinator

### Minimal integration changes outside `src/colorcut`

The changes outside `src/colorcut` should be intentionally small, explicit, and adapter-focused.

#### 1. `src/slic3r/GUI/Gizmos/GLGizmoAdvancedCut.cpp`

Minimal change:
- include the new coordinator header
- build a `ColorCutRequest` from the current selection and cut settings
- call `ColorCutCoordinator::execute`
- if the coordinator returns a handled result, apply the returned objects to the plater
- if it returns no handled result, fall back to the existing cut flow
- surface warnings returned by the coordinator

Reason:
- this is the single best entrypoint to hook color-aware cut behavior without rewriting the cut UI

#### 2. `src/CMakeLists.txt`

Minimal change:
- add the new `src/colorcut/*.cpp` files to the application or library build
- add any necessary include path for `src/colorcut`

Reason:
- build integration only

#### 3. `src/libslic3r/CMakeLists.txt`

Minimal change, only if needed:
- add `src/colorcut`-related linkage or shared library references if the subsystem is built as part of `libslic3r` instead of the GUI app layer

Reason:
- depends on where the final code is compiled, but keep this minimal

#### 4. `src/libslic3r/Model.cpp`

Minimal changes only where unavoidable:
- add small helper hooks if the coordinator or volume builder needs safe, reusable object/volume construction logic
- add repository registration touchpoints if model import must publish sidecar appearance data

Reason:
- avoid implementing deep colorcut logic here
- use this file only for helper access or adapter functions that cannot live elsewhere

#### 5. `src/libslic3r/Format/bbs_3mf.cpp`

Minimal change:
- when standard 3MF triangle color data is loaded, register it into `ColorCutAttributeRepository` through the repository bridge

Reason:
- this keeps 3MF-specific knowledge out of the core transfer layer while still making the data available to colorcut

#### 6. `src/libslic3r/Format/3mf.cpp`

Minimal change, if needed:
- parallel to `bbs_3mf.cpp`, register standard 3MF color binding data into the repository bridge if this path is used in target workflows

Reason:
- same isolation principle as above

#### 7. `src/libslic3r/Format/OBJ.cpp`

Minimal change, if needed later:
- once textured OBJ support is active, publish parsed UV/texture data into the repository bridge rather than trying to make OBJ import code perform cut-aware work directly

Reason:
- keep textured import data available without entangling import parsing with cut execution

#### 8. App/build identity files for `bambustudio-colorcut`

Minimal change, later phase:
- adjust target naming, product identity, packaging, and install metadata only after the feature path is stable enough for manual validation

Reason:
- this is required for coexistence, but should remain a delivery-stage concern instead of an early architecture dependency

### Preferred dependency direction

To keep the design clean, dependencies should roughly flow like this:

- existing cut UI -> `ColorCutCoordinator`
- `ColorCutCoordinator` -> snapshot builder, repository, geometry backend, transfer layer, volume builder
- repository bridge -> importer/exporter code
- geometry backends -> legacy cut helpers or MCUT wrappers

Avoid the reverse direction where possible:
- importer code should not know cut logic
- `ModelVolume` should not know colorcut internals
- legacy cut code should not absorb appearance transfer logic

### Integration points outside `src/colorcut`

These should be kept minimal and adapter-shaped.

#### Cut UI integration

Small changes in:
- `src/slic3r/GUI/Gizmos/GLGizmoAdvancedCut.cpp`

Needed work:
- Delegate cut execution into `ColorCutCoordinator`.
- Preserve the current behavior and UI controls.
- Surface warnings to the user when the color-aware path cannot fully preserve appearance.

#### Model and cut utilities integration

Small changes likely needed in:
- `src/libslic3r/CutUtils.cpp`
- `src/libslic3r/Model.cpp`
- possibly 3MF import/export call sites if external color state must be registered or queried

Needed work:
- Allow the new subsystem to create result volumes without duplicating too much existing logic.
- Avoid scattering color-transfer logic across legacy code.

#### Build integration

Small changes likely needed in:
- `src/CMakeLists.txt`
- possibly app naming/build-product configuration files for `bambustudio-colorcut`

Needed work:
- Add the new `src/colorcut` sources.
- Add a separate validation build target or product identity path for coexistence.

### Data flow

1. Existing cut gizmo gathers cut request.
2. `ColorCutCoordinator` inspects the selected object and its volumes.
3. `ColorCutAppearanceSnapshot` extracts all available appearance state.
4. `ColorCutGeometryBackend` executes the geometry cut and returns meshes plus provenance.
5. `ColorCutAttributeTransfer` applies appearance to output triangles and cap surfaces.
6. New `ModelVolume` and `ModelObject` instances are created.
7. Warnings and diagnostics are emitted.
8. Existing plater/model update logic consumes the result as if it were a normal cut output.

### Cut-surface color policy

Resolved default policy:
- New cap faces inherit the dominant adjacent color from the side they belong to.

Recommended fallback behavior:
- If no dominant adjacent color can be resolved, use the owning volume or object extruder/material.
- Emit a warning when fallback is used.

### Texture handling policy

Texture support is in scope, but should be implemented after the generic attribute-transfer path is stable.

Recommended texture rules:
- Preserve original UVs on inherited triangles.
- Interpolate UVs for split triangles using source-edge interpolation.
- Define a separate cap-surface treatment for textured outputs. Likely options are planar projection, nearest-border inheritance, or an explicit fallback cap material.
- Emit a warning whenever the texture path must use a fallback projection or unsupported texture semantics.

### Coexistence build policy for `bambustudio-colorcut`

The validation build should be treated as a parallel app identity, not just a renamed executable.

Expected requirements:
- different output binary name
- different application identity where needed
- separate packaging/install artifact path
- ability to run alongside a stock Bambu Studio install for manual comparison

## Sprint Plan

### Sprint 0: Plan hardening and scaffolding

[] Review current `colorcut.md` decisions and lock milestone definitions.
[] Create the initial `src/colorcut` source layout and empty module files.
[] Add `src/colorcut` to the build system.
[] Define `ColorCutTypes` and the top-level coordinator interface.
[] Define the diagnostic logging format for colorcut operations.
[] Add a design note for warning behavior and fallback policy.

### Sprint 1: Appearance snapshot and repository foundation

[] Implement `ColorCutAppearanceSnapshot` for volume config, material, and MMU segmentation.
[] Implement an external `ColorCutAttributeRepository` keyed by volume identity.
[] Add support for registering standard 3MF `VolumeColorInfo` into the repository after import.
[] Define the future extension structures for UV and texture bindings.
[] Add unit-testable conversion helpers for `mmu_segmentation_facets` to normalized triangle records.
[] Add debug dumps for captured appearance snapshots.

### Sprint 2: Legacy backend integration and provenance prototype

[] Implement `LegacyPlaneCutBackend` wrapping the current plane cut flow.
[] Define the initial provenance model for inherited triangles, split triangles, and cap triangles.
[] Build a prototype mapping from legacy cut output to provenance records.
[] Validate that provenance is sufficient to remap MMU segmentation for simple planar cuts.
[] Add warnings for cases where legacy provenance is incomplete or ambiguous.
[] Keep a clean fallback to the existing cut path during integration.

### Sprint 3: MMU-painted color preservation

[] Implement MMU segmentation transfer for inherited triangles.
[] Implement MMU segmentation transfer for split triangles.
[] Implement dominant-adjacent cap-face color assignment.
[] Add fallback to owning volume/object extruder when dominant color cannot be determined.
[] Add diagnostics showing how many triangles were inherited, split, capped, and defaulted.
[] Integrate the color-aware path into `GLGizmoAdvancedCut` behind a controlled entrypoint.
[] Manually validate on a single-volume MMU-painted object.

### Sprint 4: Imported OBJ vertex/face color preservation

[] Validate that imported OBJ vertex-color models converted to MMU paint survive cut correctly.
[] Validate that imported OBJ MTL face-color models converted to MMU paint survive cut correctly.
[] Fix any mismatches between import-generated MMU data and cut remapping assumptions.
[] Add regression tests or reproducible manual cases for OBJ vertex-color and face-color assets.
[] Ensure warnings are emitted instead of silent loss when import-side data cannot be preserved.

### Sprint 5: Standard 3MF triangle color support

[] Implement repository-backed capture of 3MF triangle color bindings for cut input volumes.
[] Extend provenance transfer to remap standard 3MF triangle color records.
[] Define cap-face color behavior for 3MF triangle-color outputs.
[] Ensure color data can be written back through the relevant export path or retained for subsequent operations.
[] Add manual validation assets for standard 3MF triangle-color cuts.
[] Document any remaining limitations in 3MF color preservation.

### Sprint 6: MCUT backend integration

[] Implement `McutCutBackend` behind the common geometry backend interface.
[] Extend the MCUT bridge to emit provenance or source-triangle mapping metadata.
[] Compare MCUT output behavior with the legacy backend on identical planar cut inputs.
[] Route supported cases to MCUT when it provides better geometry behavior.
[] Preserve warning-based fallback to the legacy backend when MCUT cannot guarantee appearance transfer.
[] Record performance and robustness differences between the two backends.

### Sprint 7: Texture and UV preservation

[] Finalize the persistent or repository-backed representation for UV and texture bindings.
[] Capture OBJ UV and texture map state into the colorcut appearance model.
[] Implement UV interpolation for split triangles.
[] Define and implement a cap-face texture policy.
[] Add warnings for texture fallback modes and unsupported semantics.
[] Validate textured OBJ cuts with manual comparison assets.
[] Document exactly which textured cases are fully supported and which are degraded-but-safe.

### Sprint 8: UI warnings, diagnostics, and polish

[] Surface user-visible warnings when color or texture preservation cannot be guaranteed.
[] Add optional debug or developer diagnostics to inspect appearance transfer results.
[] Ensure the cut workflow remains understandable and does not introduce noisy warnings for safe cases.
[] Review the coordinator path for unnecessary coupling to legacy cut code.
[] Clean up temporary debug code that should not ship in the final path.

### Sprint 9: Validation build and manual test package

[] Add a separate validation build identity for `bambustudio-colorcut`.
[] Ensure the validation build can coexist with stock Bambu Studio.
[] Create the baseline manual asset pack:
[] Single-color object.
[] MMU-painted object.
[] Imported OBJ with vertex colors.
[] Imported OBJ with MTL face colors.
[] Standard 3MF with triangle colors.
[] Textured OBJ.
[] Run manual cut validation for all baseline assets.
[] Capture defects and feed them back into earlier sprint tasks.

### Sprint 10: Release readiness and follow-through

[] Review all warning/fallback behavior and confirm it matches the plan.
[] Review code placement to ensure the bulk of the feature remains isolated under `src/colorcut`.
[] Audit build, packaging, and export paths impacted by the new repository-backed appearance data.
[] Finalize technical documentation and update this planning document with implementation notes.
[] Prepare a final validation checklist for acceptance.

### Ongoing tracking notes

[] Keep this section updated as tasks are completed.
[] Add implementation file references next to completed tasks as work lands.
[] Record blockers under the relevant sprint instead of creating a disconnected notes section.
[] Mark any scope changes explicitly so the plan remains a source of truth.

