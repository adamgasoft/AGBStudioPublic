# Executive Summary

## Objective
Build a new standalone tool that clones the current ColorCut workflow and behavior, but remains fully isolated from the existing ColorCut implementation. This new tool adds direct manipulation of the cut plane so users can deform it locally instead of being limited to a single flat plane.

## Proposed User Value
The tool would enable users to create custom non-planar cut surfaces by adjusting points on the cut plane up or down and having the surface automatically smooth itself after each edit. This supports curved, warped, and more tailored cuts while preserving the familiar ColorCut experience.

## Core Scope
- Create a separate tool with the same baseline functionality as ColorCut.
- Give the tool its own toolbar icon and invocation path.
- Allow users to click the cut plane at specific locations.
- Show local up/down controls for the selected point.
- Recompute and smooth the full cut surface automatically after each adjustment.

## Likely Implementation Areas
- A new isolated gizmo/tool entry point cloned from ColorCut.
- Separate toolbar registration and icon resources.
- A deformable surface representation for the cut plane.
- Interactive control-point editing on the surface.
- Real-time smoothing and visual feedback during editing.
- Adaptation of the downstream cut pipeline so it accepts a warped surface instead of a single plane.

## Key Design Risks
- "Standalone clone" may conflict with code reuse goals unless isolation is defined precisely.
- Automatic smoothing needs clear rules to avoid unpredictable geometry changes.
- The current cut pipeline may assume a planar cut, which could make the actual slicing logic significantly more complex than the UI implies.
- The editing UX needs guardrails so users can understand which point is selected, how far it moved, and how smoothing affects neighbors.

## Recommended Next Step
Confirm the data model for the editable surface, the required level of independence from ColorCut, and whether the underlying cut operation must support a truly non-planar cutting surface or only a visually deformed guide that still resolves into planar cuts.

## Design Plan

### Current Code Reality
- A standalone ColorCut gizmo already exists in `GLGizmoColorCut` and is already registered separately from the stock Cut gizmo in `GLGizmosManager`.
- The current low-level cut path is still fundamentally planar. `ModelObject::cut(...)` accepts plane points, and the current ColorCut legacy backend still drives that plane-based API.
- That means the new feature is not just a UI fork. It requires both a new isolated tool surface and a new geometry pipeline able to consume a warped cutting surface.

### Proposed Architecture
- Keep the stock Cut tool unchanged.
- Keep the existing ColorCut tool unchanged.
- Introduce a third, isolated tool as a working-name feature: `WarpCut`.
- Build `WarpCut` as its own gizmo, toolbar icon, UI state, and backend path so experimentation on warped cuts does not destabilize ColorCut.

### Tool-Layer Design
- Create a new gizmo entry point under `src/slic3r/GUI/Gizmos` for the new tool.
- In Sprint 1, keep this as a compile-safe shell with its own icon, name, registration, and input panel.
- In later sprints, give the gizmo its own scene state for:
	- editable control grid
	- selected control point
	- local elevation delta
	- smoothing radius and strength
	- generated preview mesh for the warped cut surface

### Surface Data Model
- Represent the editable cut surface as a 2D control grid anchored to the current planar cut frame.
- Store base plane orientation separately from deformation values.
- Each grid node carries a scalar offset along the local surface normal.
- Editing a point modifies that node and then triggers local smoothing across neighboring nodes.
- The smoothed grid is tessellated into a preview surface mesh for visualization and later geometry processing.

### Editing Model
- User starts from a planar cut aligned like the current ColorCut workflow.
- User clicks or otherwise selects a grid control point on the surface.
- UI exposes explicit up/down adjustment controls for the active point.
- Each point edit immediately recomputes a smoothed neighborhood and refreshes the preview mesh.
- No symmetry rules are applied.

### Geometry Pipeline
- Do not force warped edits through the current plane-only `ModelObject::cut(...)` API.
- Add a new backend path dedicated to warped-surface cuts.
- Expected stages:
	- convert control grid to a watertight cut surface mesh
	- intersect source object mesh with the warped surface
	- generate upper and lower result solids
	- preserve appearance and part metadata using the same transfer principles already used by ColorCut where applicable
- The existing ColorCut coordinator and attribute-transfer work can be reused selectively, but the warped cut geometry stage needs its own backend contract.

### Isolation Strategy
- Isolation should be at the feature/module level, not by copy-pasting every current ColorCut helper immediately.
- Reuse stable shared infrastructure only where it is already generic.
- Keep WarpCut-specific state, preview generation, and cut execution in new files and new types.
- Avoid modifying current ColorCut behavior during early sprints except where shared manager plumbing is required.

### Delivery Principle
- Every sprint ends with:
	- the app compiling successfully
	- the new functionality present at that sprint's intended scope
	- a handoff for user testing before deeper geometry work proceeds

## Delivery Plan

### Sprint 1: Isolated Tool Shell
- [x] Add a new standalone gizmo type and toolbar registration for WarpCut.
- [x] Add dedicated WarpCut icon assets.
- [x] Create a compile-safe WarpCut panel that states Sprint 1 scope and confirms single-object selection rules.
- [x] Keep Cut and ColorCut behavior unchanged.
- [x] Build the application successfully at sprint end.
- [x] Hand off Sprint 1 for user testing.

### Sprint 2: Surface State And Preview Scaffold
- [x] Add WarpCut-specific data structures for cut frame, control grid, selected control point, and per-node offsets.
- [x] Initialize the control grid from the existing planar cut frame.
- [x] Render a visible warped-surface preview mesh even if deformation is still limited.
- [x] Add point selection/highlight behavior on the preview grid.
- [x] Build the application successfully at sprint end.
- [x] Hand off Sprint 2 for user testing.

### Sprint 3: Point Editing And Local Smoothing
- [x] Add explicit up/down controls for the selected control point.
- [x] Recompute local smoothing after each edit.
- [x] Refresh the preview mesh immediately after every adjustment.
- [x] Add guardrails for invalid selections and out-of-range deformation.
- [x] Build the application successfully at sprint end.
- [x] Hand off Sprint 3 for user testing.

### Sprint 4: Warped Cut Backend
- [x] Introduce a new non-planar cut backend contract separate from the plane-only path.
- [x] Convert the smoothed control grid into the geometry required for cut execution.
- [x] Produce upper and lower result parts from the warped surface.
- [x] Reconnect appearance and metadata transfer where valid.
- [x] Build the application successfully at sprint end.
- [x] Hand off Sprint 4 for user testing.

Current Sprint 4 state: WarpCut now executes through its own warped-surface backend path, builds dense cutter volumes from the smoothed control grid, and applies the resulting upper/lower cut objects back into the model.

### Sprint 5: Hardening And Workflow Completion
- [ ] Add validation, diagnostics, and failure messaging for unstable warped cuts.
- [ ] Improve usability of selection, edit feedback, and reset behavior.
- [ ] Verify undo/redo behavior for WarpCut edits.
- [ ] Verify interaction with existing object visibility and clipping behavior.
- [ ] Build the application successfully at sprint end.
- [ ] Hand off Sprint 5 for user testing.
