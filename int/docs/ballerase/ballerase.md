In this, we want to create another custom extension for the toolbar, in the same fashion as wavecut... a completely isolated extension, try to minimize changes to files external to it... 

In this extension, I want to allow the user to select either a sphere or cube, and be able to adjust it's width (overall size)... 

Then, interactively, the user should be able to use the shape to "erase" parts of the target object/mesh. In interactively doing it, the object should display monocolor, to improve performance... as the user makes their "erasures", keep track of the progress. when the user then clicks "apply" in the tool, update the object, and ensure color is preserved in the remainder of the object.

## Executive Summary

This feature is a new, self-contained toolbar extension modeled after WaveCut, but isolated so it minimizes impact on unrelated files and systems. The tool will let the user choose an eraser primitive, sphere or cube, and perform true volumetric boolean subtraction against only the currently selected object instance.

The editing workflow is explicitly interactive and non-destructive until Apply. The user will place and size erase primitives, accumulate multiple erase strokes as a single pending union, preview the result in a high-performance single-color editing mode, and either continue editing, undo/reset pending strokes, or commit the final result. During this mode, all non-selected scene content should be hidden so the user sees only the edited object.

The next major requirement is painter-style interaction. BallEraser should support click-and-drag authoring directly from the eraser cursor, capture a continuous path of placements while dragging, and otherwise fall back to the same camera/navigation behavior as the existing paint tools when the drag did not begin on the eraser cursor or edited object. This turns BallEraser into a hybrid between a classic gizmo and the existing painter workflow.

The eraser shape requirements are now defined. Sphere mode uses a single overall size. Cube mode must support separate X, Y, and Z dimensions, but does not need independent cube rotation because the user is expected to rotate the object itself instead.

When the user clicks Apply, the system should compute the final subtraction result, preserve per-triangle or equivalent MMU/color data on all surviving geometry wherever possible, and support either of two post-split outcomes when the subtraction creates disconnected bodies: keep them grouped in one object with multiple volumes, or split them into separate objects, based on a user-selectable option.

Tool dismissal is also part of the feature now. A single left click outside the edited object and outside the BallEraser cursor/tooling should behave like the default paint-tool exit path, but if there are pending erase strokes the tool must stop and prompt the user to apply, discard, or remain in the tool.

At a high level, the goal is an interactive volumetric subtraction workflow with seven priorities: isolation from existing tools, smooth live editing performance, accumulated stroke preview and in-tool undo/reset, painter-style drag authoring, paint-tool-consistent camera/navigation behavior when BallEraser does not own the drag, correct final geometry subtraction, and preservation of original color data on the remaining mesh.

## Clarifying Questions

1. Should the erase operation behave as a true boolean subtraction volume, meaning any mesh volume overlapped by the sphere or cube is removed from the target when applied?
A)Yes
2. Should multiple erase strokes accumulate as a union of all erase volumes before Apply, or should each stroke be processed independently in sequence?
A)Yes
3. Do you want the tool to affect only the currently selected object instance, or all instances that share the same underlying model object?
A)Only the selected
4. For the sphere and cube controls, is a single overall size parameter sufficient, or do you want separate X/Y/Z dimensions for the cube later?
A)Seperate X, Y, and Z
5. Should the eraser primitive support rotation for the cube, or should the cube remain axis-aligned relative to the gizmo/tool orientation?
A)No, the user should rotate the object instead
6. When you say keep track of progress, do you mean tracking the accumulated erase volumes/strokes for preview and undo within the tool, or do you also want a visible progress indicator for the final Apply computation?
A)tracking the accumulated erase volumes/strokes for preview and undo within the tool
7. During interactive editing, should the monocolor preview affect only the target object being edited, or should the rest of the scene also be visually simplified or dimmed?
A)rest of the scene should be invisible, so we only see the selected object
8. On Apply, should color preservation work like ColorCut, preserving per-triangle or per-face color/MMU assignment on surviving geometry wherever possible?
A)Yes
9. If an erase operation splits the object into multiple disconnected bodies, should the result remain one object with multiple volumes, or should it split into separate objects?
A)Provide a selection option to the user, and support both.
10. Should the tool support cancel/reset of all pending erase strokes before Apply, and should those pending strokes be integrated with the normal undo/redo stack only after Apply?
A)Yes

## Technical Design / Implementation

### 1. Feature Scope and Constraints

The BallEraser feature should be implemented as a dedicated toolbar gizmo extension, following the architectural pattern of WaveCut but with minimal coupling to unrelated editing systems. The design should avoid broad changes to generic mesh-editing code unless those changes are necessary to support reusable boolean or color-transfer utilities.

Primary constraints:

- Operate only on the currently selected object instance during editing.
- Accumulate multiple erase strokes before Apply.
- Keep interactive preview fast by avoiding repeated full-geometry commits during stroke authoring.
- Support both discrete placement and continuous drag-authored stroke capture.
- Own mouse interaction only when the drag begins on the eraser cursor or edited object.
- Preserve the existing paint-tool camera/navigation behavior for drags that BallEraser does not own.
- Support outside-click dismissal with a pending-stroke confirmation path.
- Preserve original color/MMU data on surviving faces after Apply.
- Support two output modes after Apply when disconnected islands are produced:
	- keep as one object with multiple volumes
	- split into separate objects

### 2. User-Facing Workflow

Expected interaction flow:

1. User activates BallEraser from the toolbar.
2. All scene content except the selected object becomes hidden.
3. The selected object switches to monocolor preview mode.
4. User selects eraser type:
	 - sphere
	 - cube
5. User adjusts eraser dimensions:
	 - sphere: overall diameter or radius-derived size control
	 - cube: X, Y, Z dimensions
6. User hovers the eraser over the object and either places a discrete stroke or starts a drag from the eraser/object surface.
7. If the drag begins on the eraser/object, BallEraser captures the gesture and samples a continuous path of erase placements.
8. If the drag begins away from the eraser/object, the mouse behaves like the paint tools for pan/rotate/navigation instead of creating erase strokes.
9. Each discrete placement or completed drag path is stored as pending erase geometry and reflected in the preview state.
10. User can undo the last pending stroke, clear all pending strokes, or continue adding more.
11. User chooses post-apply split behavior:
	 - keep grouped
	 - split into separate objects
12. User clicks Apply, or clicks outside the object/tool and is prompted to apply, discard, or stay if pending strokes exist.
13. Final boolean subtraction is executed against the selected instance.
14. Surviving geometry is rebuilt with color/MMU data preserved where possible.
15. Scene visibility returns to normal.

### 3. Architecture Overview

Suggested implementation structure:

- `src/balleraser/`
	- core BallEraser feature state and preview logic
	- stroke accumulation model
	- painter-style stroke capture/session ownership logic
	- eraser primitive generation helpers
	- apply/commit pipeline orchestration
- GUI gizmo layer
	- toolbar registration
	- input handling
	- live preview rendering
	- parameter panel controls
- geometry backend layer
	- boolean subtraction against accumulated union volume
	- result extraction and optional split handling
- appearance transfer layer
	- reuse existing ColorCut-style color preservation where possible

Preferred separation of responsibilities:

- Gizmo layer owns interaction, preview mode, parameter editing, and stroke list management.
- Interaction ownership logic owns hover classification, drag capture, and pass-through to camera navigation when BallEraser does not own the gesture.
- Backend layer owns boolean generation, subtraction, mesh cleanup, and disconnected body handling.
- Appearance layer owns color/MMU transfer from original mesh to final mesh.

### 4. Core Data Model

Recommended internal data structures:

#### `BallEraserPrimitiveType`

- `Sphere`
- `Cube`

#### `BallEraserStroke`

Represents one pending erase operation.

Fields should include:

- primitive type
- one or more sampled center positions in selected-instance space
- dimensions
	- sphere: radius or diameter-derived size
	- cube: X, Y, Z extents
- generated mesh or lazily generated mesh handle
- source gesture type
	- discrete placement
	- continuous drag capture
- path simplification / spacing metadata used to replay the stroke deterministically
- insertion order/index for undo

#### `BallEraserSession`

Represents the full in-progress editing state.

Fields should include:

- source object reference
- selected instance index
- original appearance snapshot
- original visibility state of scene objects
- preview material/monocolor state
- list of pending strokes
- accumulated preview union mesh or acceleration structure
- split-output option
- current hover target classification
	- eraser cursor
	- edited object
	- empty scene / pass-through camera region
- active drag state and sampled in-progress path
- pending-exit confirmation state when unsaved strokes exist
- dirty flags for preview rebuild

### 5. Coordinate Space Strategy

This feature should be explicit about coordinate spaces to avoid the same class of errors that appeared in ColorCut/WarpCut work.

Recommended rule:

- Author all stroke placement in selected-instance local editing space.
- Convert the selected source mesh into the same instance-local space for preview and final apply.
- Keep stroke accumulation and boolean subtraction in that shared local space.
- Only convert back to object/volume space when constructing final output objects.

This reduces transform ambiguity and makes stroke replay deterministic.

### 6. Preview Strategy

Interactive preview should not repeatedly rebuild full final mesh output on every mouse move. Instead, use a two-stage model:

#### Lightweight interactive stage

- render selected object in monocolor
- render current eraser primitive overlay
- render pending stroke footprints or ghosted accumulated erase regions
- hide all other scene objects

#### Deferred geometry stage

- only rebuild expensive subtraction result when needed for a committed stroke preview checkpoint or final Apply
- prefer accumulating erase primitives as meshes/volumes first, then performing one union/subtract pass on Apply

If live boolean preview is too expensive, the fallback should be:

- preview stroke volumes only
- show pending erase regions conceptually rather than exact subtracted mesh
- compute exact result only on Apply

That fallback is acceptable if it significantly improves responsiveness.

### 7. Painter-Style Interaction Model

The new Sprint 6 behavior changes BallEraser from a mostly panel-driven gizmo into a hybrid gizmo/painter interaction model.

Recommended interaction ownership rules:

- BallEraser should only capture a drag when the initial mouse-down lands on the eraser cursor or a valid hit on the edited object.
- Mouse-down outside the eraser/object should be passed through so pan/rotate/orbit behavior matches the existing paint tools.
- BallEraser should classify hover and mouse-down targets explicitly instead of inferring ownership after movement starts.
- Left-click outside the object and outside the tool should request gizmo exit, but must first prompt if pending strokes exist.

Recommended reuse points:

- study and reuse patterns from `GLGizmoPainterBase` and the existing painting gizmos for camera pass-through expectations, hover/raycast behavior, and exit behavior
- reuse painter-style cursor and projected mouse-position concepts where they help, but do not force BallEraser into triangle-painting abstractions that do not fit volumetric stroke capture

Implementation note:

- BallEraser likely should not become a literal `TriangleSelector`-based painting gizmo because its authored result is a volumetric path of erase primitives, not painted triangle-state metadata.
- However, it should align with the painter-tool interaction contract seen by the user.

### 8. Stroke Capture Model

Continuous drag authoring should produce a single logical pending stroke entry even if it is internally represented by many sampled primitive placements.

Recommended capture pipeline:

1. On mouse-down over the eraser/object, start an in-progress stroke capture.
2. Sample mouse movement into selected-instance-local placement points using a distance threshold.
3. Convert the sampled path into a replayable list of primitive placements.
4. Optionally simplify or merge redundant placements to control boolean cost.
5. Commit the captured path as one pending stroke entry when the drag ends.

Important design rule:

- undo should remove the whole captured drag stroke, not one sample point at a time.

Performance note:

- sample spacing must be coarse enough to avoid explosive boolean cost on long drags, but dense enough that the resulting erased path feels continuous.

### 9. Eraser Primitive Generation

#### Sphere

- generate a triangulated sphere mesh at a resolution appropriate for boolean stability and interaction speed
- parameterized by one size control

#### Cube

- generate a box mesh with separate X/Y/Z dimensions
- keep axis-aligned in tool/local editing space
- no independent cube rotation controls

Primitive mesh generation should be isolated in helper utilities so the session stores stable, replayable stroke definitions rather than only transient render state.

### 10. Boolean Pipeline

Recommended apply pipeline:

1. Convert selected source mesh to selected-instance local space.
2. Build meshes for all pending erase strokes.
3. Union all stroke volumes into a single erase mesh if practical.
4. Subtract erase mesh from source mesh using the existing boolean stack.
5. Clean and validate the result.
6. Detect disconnected shells/components.
7. Materialize output according to user split option.
8. Transfer color/MMU data to surviving geometry.
9. Replace only the selected instance/object result.

Implementation note:

- If unioning all strokes first is more stable and cheaper than repeated sequential subtraction, prefer union-first.
- If union-first is unreliable for some primitive counts, sequential subtraction may be used internally, but the visible feature behavior should still be “accumulated pending union before Apply.”

### 11. Color Preservation Strategy

Color preservation should align with the ColorCut approach where possible.

Recommended strategy:

- capture an appearance snapshot before entering edit/apply
- after final subtraction, transfer appearance from original source triangles to surviving triangles by nearest compatible geometric match in the shared local space
- preserve MMU/per-triangle assignments on unchanged or surviving surfaces wherever possible
- use documented fallback behavior only for genuinely new cut surfaces or triangles that cannot be mapped confidently

Important distinction:

- unlike ColorCut, there is no “cap color” requirement in the current request
- new erase-created surfaces should default to a deterministic fallback rule only if they cannot inherit source appearance

### 12. Object Splitting Behavior

Two output modes are required:

#### Keep grouped

- produce one result object containing multiple volumes or bodies if the boolean creates disconnected components

#### Split objects

- produce separate objects for each disconnected component

UI should expose this as a simple user option before Apply. The backend should therefore return connected-component-aware geometry rather than assuming a single output shell.

### 13. Undo / Reset Model

Within the BallEraser session, undo should apply to pending strokes, not to fully committed geometry yet.

Recommended behavior:

- `Undo last stroke`: removes the most recent pending erase stroke
- `Clear all`: removes all pending strokes and restores preview-only state
- `Cancel`: exits BallEraser without committing any geometry changes
- `Apply`: commits a single undoable operation to the normal application undo/redo stack
- `Outside click with no pending strokes`: leaves the tool immediately
- `Outside click with pending strokes`: prompts the user to apply, discard, or stay in the tool

This keeps interactive editing lightweight while preserving normal application history semantics.

### 14. Scene Visibility and Render State

While BallEraser is active:

- selected target object remains visible
- all non-selected scene content becomes invisible
- target object uses monocolor preview shading
- eraser primitive and pending stroke feedback remain visible

On exit, cancel, or apply completion:

- restore prior scene visibility state
- restore target object normal appearance mode

This requires explicit capture and restoration of scene visibility state at session start/end.

### 15. Integration Points

Likely integration points include:

- toolbar registration similar to WaveCut
- a new gizmo class for BallEraser interactions
- painter-gizmo interaction patterns from `GLGizmoPainterBase`, `GLCanvas3D`, and the existing painting gizmos
- geometry boolean utility reuse from existing cut/boolean infrastructure
- appearance transfer reuse from ColorCut utilities where applicable
- object/volume construction utilities already used by cut workflows

The implementation should prefer reuse of proven backend utilities but keep the BallEraser orchestration isolated in its own subsystem.

### 16. Risks and Mitigations

#### Risk: live preview too slow

Mitigation:

- separate stroke-authoring preview from final exact boolean apply
- hide full scene and use monocolor target rendering

#### Risk: transform mismatch causes bad subtraction or color transfer

Mitigation:

- define one canonical selected-instance local space for both stroke meshes and source mesh
- document all transform conversions in code

#### Risk: color transfer fails on newly triangulated surfaces

Mitigation:

- reuse ColorCut-style nearest-source matching
- add deterministic fallback only for unmatched new surfaces

#### Risk: disconnected-body handling complicates output construction

Mitigation:

- make connected-component extraction an explicit backend step, not an afterthought

#### Risk: BallEraser input conflicts with camera navigation

Mitigation:

- make drag ownership explicit at mouse-down time
- follow `GLGizmoPainterBase` behavior for pass-through navigation when BallEraser does not own the gesture

#### Risk: continuous drag sampling creates too many primitive placements

Mitigation:

- define spacing thresholds and path simplification rules up front
- treat one drag as one logical stroke with internal sample reduction

#### Risk: outside-click dismissal causes accidental data loss

Mitigation:

- add a dedicated prompt path whenever pending strokes exist
- keep apply, discard, and stay-in-tool options explicit

## Sprint Delivery Plan

### Sprint Goal

Deliver BallEraser as a usable isolated toolbar feature with interactive discrete and drag-authored stroke capture, paint-style camera/input behavior, apply-time boolean subtraction, preserved remaining color, and selectable split behavior.

### Sprint 0 - Discovery and Scaffolding

Objective:

- establish the extension shell and verify reuse points before deeper implementation

Task tracking:

- [x] Confirm WaveCut registration/integration points to mirror
- [x] Create `balleraser` module skeleton and source layout
- [x] Add toolbar entry and basic activation/deactivation plumbing
- [x] Define core enums and session data structures
- [x] Document canonical coordinate space in code comments / design notes

Exit criteria:

- [x] BallEraser can be activated from toolbar and enter a dedicated tool mode

### Sprint 1 - UI and Session Workflow

Objective:

- provide the editing shell and stroke/session management without final geometry commit yet

Task tracking:

- [x] Add parameter panel for primitive selection
- [x] Add sphere size control
- [x] Add cube X/Y/Z controls
- [x] Add split-output option control
- [x] Hide non-selected scene objects while active
- [x] Switch selected object to monocolor preview mode
- [x] Implement pending stroke list/session state
- [x] Implement add stroke action
- [x] Implement undo last pending stroke
- [x] Implement clear all pending strokes
- [x] Implement cancel/exit restoration path

Exit criteria:

- [x] User can enter tool mode, place/manage pending strokes, and exit cleanly with scene state restored

### Sprint 2 - Primitive Geometry and Preview

Objective:

- generate stable eraser primitives and visualize pending work clearly

Task tracking:

- [x] Implement sphere primitive mesh generation
- [x] Implement cube primitive mesh generation with X/Y/Z extents
- [x] Store strokes in selected-instance local space
- [x] Render active eraser primitive overlay
- [x] Render pending stroke feedback/ghosting
- [x] Add lightweight preview invalidation/rebuild logic
- [x] Validate preview responsiveness on representative meshes

Exit criteria:

- User can interactively place sphere/cube erase strokes with acceptable responsiveness

### Sprint 3 - Apply-Time Boolean Backend

Objective:

- convert pending strokes into final erased geometry

Task tracking:

- [x] Build accumulated erase mesh from pending strokes
- [x] Implement union-first pending stroke accumulation
- [x] Implement subtraction from selected source mesh
- [x] Add result cleanup and validation
- [x] Extract connected components from result geometry
- [x] Implement grouped-output mode
- [x] Implement split-output mode
- [x] Build output object(s)/volume(s) from result geometry

Exit criteria:

- Apply produces valid erased geometry for both grouped and split modes.
- Current Sprint 3 scope is intentionally conservative: the backend is wired for single-instance objects made only of model-part volumes, with appearance transfer and richer object-volume preservation deferred to later sprints.

### Sprint 4 - Color / MMU Preservation

Objective:

- preserve appearance on surviving geometry reliably

Task tracking:

- [x] Capture source appearance snapshot before apply
- [x] Reuse or adapt ColorCut appearance transfer utilities
- [x] Map surviving result triangles back to source triangles in canonical local space
- [x] Preserve MMU/per-triangle color where matches are valid
- [x] Define fallback appearance for unmatched new erase-created surfaces
- [ ] Validate color preservation on colored and MMU-tagged models

Current Sprint 4 scope note:

- BallEraser now routes erased outputs through `ColorCutAttributeTransfer::reapply_from_single_source(...)`.
- To keep that transfer path correct, the current implementation is intentionally limited to single-instance objects with exactly one source model-part volume.
- Runtime validation on representative colored/MMU-tagged models is still pending.

Exit criteria:

- Remaining geometry preserves original appearance with acceptable fallback behavior only on new surfaces

### Sprint 5 - Integration, Undo, and Hardening

Objective:

- finish production workflow and reduce regression risk

Task tracking:

- [x] Commit Apply as one undoable application operation
- [x] Ensure Cancel leaves source object untouched
- [x] Ensure reset/clear only affects in-session strokes
- [x] Restore scene visibility and appearance state on all exit paths
- [x] Add warnings/error handling for invalid boolean results
- [x] Keep hardening changes isolated to BallEraser-related session, gizmo, and backend code paths where possible

Current Sprint 5 scope note:

- Apply remains a single plater snapshot operation (`"Ball erase"`) and no model mutations occur during in-session stroke editing, clear, or cancel.
- Preview isolation and monocolor overrides are now explicitly restored before preview reapplication on data changes and when leaving the gizmo.
- BallEraser now validates generated result objects before commit and cancels Apply if the boolean output is empty, null, volume-less, or non-manifold.
- Remaining runtime, workflow, and performance validation is deferred to the final validation sprint so the painter-style interaction work can land first.

### Sprint 6 - Painter-Style Interaction Foundation

Objective:

- align BallEraser input ownership and scene presentation with the existing paint-tool experience

Task tracking:

- [x] Capture painter-tool event-routing rules from `GLGizmoPainterBase::gizmo_event(...)`, related painter gizmos, and `GLCanvas3D` so BallEraser can match existing drag ownership and pass-through behavior
- [ ] Document the BallEraser-specific interaction contract in this file: what counts as a captured drag, what should fall through to camera/navigation, and when outside clicks should dismiss the tool
- [x] Extend `BallEraser::Session` in `src/balleraser/BallEraserSession.hpp` with hover-target classification, drag-ownership state, and pending-exit confirmation state
- [x] Add `GLGizmoBallEraser` helpers for hover classification of eraser cursor, edited object, and empty scene without mutating pending strokes
- [x] Rework BallEraser mouse-down / drag / mouse-up handling in `src/slic3r/GUI/Gizmos/GLGizmoBallEraser.cpp` so capture begins only when the initial hit is on the eraser/object and otherwise falls through cleanly
- [x] Align isolated-object preview setup and teardown with the painter-style editing view while preserving the existing Sprint 5 preview restore guarantees
- [x] Add outside-click dismissal detection in `GLGizmoBallEraser` with a minimal `Apply` / `Discard` / `Stay` confirmation shell when pending strokes exist
- [x] Keep the input-routing and session-state changes contained to BallEraser-specific files unless a narrow shared gizmo/canvas hook is proven necessary

Current Sprint 6 status note:

- BallEraser now receives gizmo-manager mouse events, tracks hover state for empty scene vs edited object vs active cursor, and only captures left-click interaction when the initial hit begins on the edited object/cursor.
- While hovering the selected object, the active erase center follows real mesh hits in BallEraser's selected-instance local space, and the same capture foundation now supports both discrete click placement and Sprint 7 drag-path accumulation.
- Empty-scene left clicks are now intercepted by BallEraser so the gizmo can either close immediately or present an `Apply` / `Discard` / `Stay` confirmation when pending strokes exist.
- Preview isolation still reuses the Sprint 5 restore/apply path, but the panel and scene preview now emphasize authoring state rather than debug state, including dedicated in-progress stroke feedback.

Exit criteria:

- BallEraser behaves like a paint-style tool with respect to object isolation, input capture, camera pass-through, and safe dismissal

### Sprint 7 - Continuous Stroke Authoring

Objective:

- support click-and-drag erase authoring as one logical pending stroke

Task tracking:

- [x] Extend `BallEraser::Stroke` in `src/balleraser/BallEraserSession.hpp` so one logical stroke can represent either a single placement or a captured drag path
- [x] Add in-progress drag accumulation state in `BallEraser::Session`, including the initial hit point, latest sampled point, and any spacing/simplification metadata needed for replay
- [x] Implement drag-start gating in `GLGizmoBallEraser.cpp` on top of Sprint 6 ownership rules so only valid object/cursor hits begin stroke capture
- [x] Sample continuous drag paths into selected-instance-local placement points using distance-based spacing thresholds that work for both sphere and cube primitives
- [x] Convert captured sample paths into replayable primitive-placement batches without committing partial geometry during the drag
- [x] Treat one completed drag gesture as one pending-stroke entry so pre-Apply clear/undo semantics remain coherent
- [x] Render in-progress drag feedback in the gizmo preview path before the stroke is committed into `pending_strokes`
- [x] Preserve existing discrete click placement behavior by routing single clicks through the same stroke representation used for drag-authored strokes

Current Sprint 7 status note:

- `BallEraser::Stroke` now stores one-or-more sampled placement centers plus gesture type, so discrete clicks and drag-authored paths share one replayable representation.
- Sprint 6 capture ownership now seeds an in-progress stroke on mouse-down, adds sampled placements during tool-owned drags using primitive-size-based spacing, and commits the whole path as one pending stroke on mouse-up.
- The preview now renders committed strokes and the in-progress drag path separately, and the panel no longer shows temporary hover/drag debug state.

Exit criteria:

- user can drag the eraser across the object and get one coherent pending stroke representing the captured path

### Sprint 8 - Stroke Replay, Apply Semantics, and UX Completion

Objective:

- ensure the new painter-style strokes survive replay, apply, and exit flows without regressing earlier BallEraser behavior

Task tracking:

- [x] Update `src/slic3r/GUI/Gizmos/BallEraserBackend.hpp/.cpp` so apply-time replay consumes both single-placement strokes and drag-authored placement batches through one boolean path
- [x] Reconcile preview-time stroke expansion and apply-time backend replay so sphere/cube drag paths produce the same effective erased volume the user saw before Apply
- [x] Verify mixed discrete-plus-drag pending stroke editing semantics in `GLGizmoBallEraser` for clear, per-session undo expectations, cancel, and Apply
- [x] Finish outside-click exit behavior by wiring the `Apply` / `Discard` / `Stay` outcomes back into the existing preview restore and session reset flows
- [x] Ensure uncaptured drag, pan, and rotate input still behaves like the painter tools after BallEraser-specific capture rules are added
- [x] Update `src/balleraser/ballerase.md` and any inline BallEraser implementation notes to reflect the final stroke/session model once the interaction code settles

Current Sprint 8 status note:

- Pending strokes now share one placement-path representation in both preview and backend replay, so discrete clicks and drag-authored paths follow the same primitive expansion rules before and during Apply.
- `Clear`, `Undo`, `Cancel`, outside-click dismissal, and `Apply` now operate on the mixed discrete-plus-drag queue without splitting one drag into multiple undo entries, and `Apply` finalizes any captured in-progress stroke before running the boolean backend.
- Uncaptured left-click/drag input still falls through to the canvas path, while BallEraser-owned interaction remains limited to pointer sequences that begin on the edited object or active eraser cursor.

Exit criteria:

- Feature is end-to-end usable, painter-style interaction is coherent, and the new drag workflow is stable enough for final validation

### Sprint 9 - Validation, Performance, and Regression Closure

Objective:

- close the deferred runtime, workflow, and regression risk once the painter-style implementation has settled

Task tracking:

- [ ] Validate color preservation on colored and MMU-tagged models
- [ ] Test on large meshes for responsiveness and memory usage
- [ ] Test split/grouped result behavior with both discrete and drag-authored strokes
- [ ] Test instance-specific behavior carefully against the current single-instance guardrails
- [ ] Extend `sandboxes/balleraser_validation/main.cpp` coverage for drag-authored stroke replay, grouped/split outputs, and failure diagnostics
- [ ] Re-run the BallEraser validation sandbox and app-level workflow checks after painter-style interaction lands
- [ ] Verify minimal impact outside BallEraser-related files after the full feature stack is integrated
- [ ] Capture any follow-up perf or correctness fixes required by the above validation pass

Exit criteria:

- BallEraser passes deferred runtime and workflow validation with acceptable responsiveness and no new cross-tool regressions

### Recommended Delivery Order

If this needs to be staged for incremental validation, implement in this order:

1. Tool scaffolding and session shell
2. Primitive controls and pending stroke management
3. Monocolor isolated preview mode
4. Apply-time boolean subtraction without color preservation
5. Connected-component grouped/split output
6. Color/MMU preservation
7. Painter-style interaction ownership and exit behavior
8. Continuous drag stroke capture
9. Drag-stroke replay and UX completion
10. Deferred validation, performance, and regression cleanup

### Definition of Done

BallEraser is done when:

- it is reachable from the toolbar as an isolated extension
- it operates only on the selected instance
- it supports sphere and cube erase strokes
- cube supports X/Y/Z dimensions
- pending strokes accumulate before Apply
- it supports both discrete placement and painter-style drag-authored erase strokes
- in-tool undo/reset works before Apply
- non-selected scene objects are hidden during editing
- selected object uses monocolor preview during editing
- camera/navigation behavior matches the paint tools when BallEraser does not own the drag
- clicking outside the tool/object exits safely and prompts if pending strokes exist
- Apply performs true subtraction
- grouped and split output modes both work
- surviving geometry preserves original color/MMU data as intended
- Apply is integrated with normal undo/redo as a single committed operation
