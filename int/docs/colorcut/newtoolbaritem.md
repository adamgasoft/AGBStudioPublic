# New Toolbar Item Analysis

## Goal

Add a new 3D gizmo toolbar button that launches a separate cut-like tool interface under ColorCut ownership. The new tool must start as a functional copy of the existing Cut gizmo behavior, but live as an independent implementation that can evolve without changing the stock Cut tool.

## Updated Direction

This document now assumes the implementation strategy is:

1. keep the existing Cut tool untouched
2. create a new ColorCut-owned gizmo entry with its own icon and UI identity
3. copy the relevant Cut functionality into a new self-contained implementation
4. place the copied behavior and any new supporting code under `src/colorcut` as much as practical
5. allow the new implementation to diverge freely after parity is reached

That is a deliberate fork, not a refactor of the stock Cut path.

## Hard Constraint

Do not modify the behavior of the existing Cut tool.

That means:

- no changes to `GLGizmoAdvancedCut` logic
- no changes to stock Cut execution policy
- no attempt to make stock Cut delegate into shared ColorCut controller code
- no refactor whose main purpose is to share internals with the new tool

Allowed changes are the ones required to register and host a second gizmo cleanly:

- new `GLGizmosManager::EType` entry
- new gizmo registration in the manager
- new icon resources
- manager-side behavior branching so the new gizmo can behave like a cut-like tool
- build system registration for the new files

## Important Distinction

There are two different toolbars in this codebase:

- the general application toolbar and edit commands, including clipboard-style cut
- the 3D gizmo toolbar, which hosts Move, Rotate, Scale, Cut, Mesh Boolean, and similar object tools

This work targets the 3D gizmo toolbar only.

## Current Baseline We Are Copying

The current cut feature is centered on `GLGizmoAdvancedCut`.

Relevant files:

- `src/slic3r/GUI/Gizmos/GLGizmosManager.hpp`
- `src/slic3r/GUI/Gizmos/GLGizmosManager.cpp`
- `src/slic3r/GUI/Gizmos/GLGizmoAdvancedCut.hpp`
- `src/slic3r/GUI/Gizmos/GLGizmoAdvancedCut.cpp`
- `src/libslic3r/CutUtils.hpp`
- `src/libslic3r/CutUtils.cpp`
- `src/colorcut/ColorCutCoordinator.hpp`
- `src/colorcut/ColorCutCoordinator.cpp`

Current wiring:

1. `GLGizmosManager::EType` contains `Cut`.
2. `GLGizmosManager::init()` registers `GLGizmoAdvancedCut(m_parent, EType::Cut)`.
3. `GLGizmoAdvancedCut::get_icon_filename()` binds the button to `toolbar_cut.svg` and `toolbar_cut_dark.svg`.
4. `GLGizmoAdvancedCut::on_render_input_window()` owns the stock panel shell.
5. `GLGizmoAdvancedCut::perform_cut()` owns the stock execution path, including legacy flow and ColorCut dispatch for supported requests.

## What The Existing Cut Implementation Includes

`GLGizmoAdvancedCut.cpp` is 2763 lines long and already contains the core functional surface we want as the starting point.

The existing tool owns:

- plane position and orientation state
- grabber behavior and hit testing
- keyboard shortcut registration
- selection validation
- panel rendering and button handling
- cut option state
- connector and contour-related states
- groove-related states
- request building and execution
- post-cut repair prompting
- restore and close behavior

## Decision

For this implementation, we should copy the functionality rather than extract a shared controller first.

Reason:

- you explicitly want independence from future stock Cut changes
- the existing class does not expose clean extension points
- subclassing is awkward because most state is private and some logic hardcodes Cut identity
- refactoring the stock tool to share internals would violate the requirement to leave it alone

So the new tool should be treated as a maintained fork with ColorCut ownership.

## Architecture For The Copy-Based Approach

### Summary

Create a second gizmo class in the GUI layer, but move the copied implementation details into ColorCut-owned files so the long-term center of gravity sits under `src/colorcut`.

### Proposed Structure

GUI-facing wrapper:

- `src/slic3r/GUI/Gizmos/GLGizmoColorCutTool.hpp`
- `src/slic3r/GUI/Gizmos/GLGizmoColorCutTool.cpp`

ColorCut-owned copied implementation:

- `src/colorcut/ColorCutGizmoImpl.hpp`
- `src/colorcut/ColorCutGizmoImpl.cpp`
- `src/colorcut/ColorCutGizmoState.hpp`
- `src/colorcut/ColorCutGizmoUI.hpp`
- `src/colorcut/ColorCutGizmoExecution.hpp`

The wrapper should stay small and mostly forward calls into the ColorCut-owned implementation. The copied behavior should be moved into the new ColorCut files as code is brought over from `GLGizmoAdvancedCut`.

### Why This Layout Fits The Requirement

- the stock Cut implementation remains the source we copy from, not something we edit
- the new implementation becomes self-contained under ColorCut ownership
- future ColorCut-specific UI growth happens in ColorCut files, not in stock Cut files
- any later cleanup can happen inside the new implementation without risking regressions in stock Cut

## What Must Not Be Reused By Reference

To preserve independence, the new tool should not depend on stock Cut internals at runtime.

Avoid:

- subclassing `GLGizmoAdvancedCut`
- calling protected or private Cut-specific helpers through friendship or access changes
- moving stock Cut state into shared files before parity is achieved
- making the new tool call back into `GLGizmoAdvancedCut` for execution or panel rendering

Using common lower-level libraries is still fine:

- `libslic3r` cut utilities
- existing ColorCut backend types and coordinator
- generic gizmo base infrastructure
- generic plater and selection APIs

## Manager-Level Work Still Required

Even with a full copy, the manager must still know about the second tool.

Expected manager work:

- add a new `EType`, for example `ColorCutTool`
- register the new gizmo in `init()`
- add enum-to-string conversion
- give the new tool the same cut-like manager behavior where appropriate
- make sure close, selection, active plate, outline, and drag behavior match intended cut-like semantics

The clean way to do that is still to add a helper such as `is_cut_like_gizmo(EType)`, but this helper is only for manager behavior. It is not a shared controller between the two tools.

## Recommended Copy Boundary

The copy should start from the stock Cut tool's user-visible and execution-visible behavior, then be reorganized into ColorCut-owned files as it is transplanted.

Copy these categories first:

- activability and selection checks
- plane and grabber state
- plane transform math
- input handling for the cut plane
- panel shell and basic options
- perform action flow
- warning and validation flow
- close and reset flow

Copy these later only if needed for parity:

- connector editing behavior
- contour editing behavior
- groove mode behavior
- serialization and restore details
- repair-related branches that are not needed for the first ColorCut release

## Progressive Implementation Plan

The plan below is intended to be dispatchable through later automation. Each phase should leave the tree buildable.

### Phase 0: Freeze The Scope And Naming

Objective:

Define the fork identity before code changes start.

Tasks:

1. Choose final naming for the new tool: `ColorCutTool`, `ColorCut`, or another permanent label.
2. Choose final class names for the wrapper and copied implementation.
3. Decide whether the first automation pass targets full parity with stock Cut or plane-cut-first parity.
4. Record the rule that stock Cut files are read-only reference files for this effort.

Deliverable:

- stable names and scope rules that future automation can follow consistently

### Phase 1: Scaffold The New Gizmo Entry

Objective:

Make the new tool appear as a second independent gizmo button.

Tasks:

1. Add `ColorCutTool` to `GLGizmosManager::EType`.
2. Register `GLGizmoColorCutTool` in `GLGizmosManager::init()`.
3. Add enum-to-string mapping and any lookup support needed by the manager.
4. Add `toolbar_colorcut.svg` and `toolbar_colorcut_dark.svg`.
5. Add the new gizmo sources to the build.
6. Implement a stub panel that confirms the new tool activates independently.

Deliverable:

- visible second toolbar button with a distinct icon and an independently opening panel

### Phase 2: Create The Self-Contained Copy Shell

Objective:

Establish the ColorCut-owned file structure that will receive copied behavior.

Tasks:

1. Create `ColorCutGizmoImpl` files under `src/colorcut`.
2. Create state and UI helper files under `src/colorcut`.
3. Wire `GLGizmoColorCutTool` to delegate into `ColorCutGizmoImpl`.
4. Keep the wrapper responsible only for gizmo registration, identity, and base-class integration.
5. Verify the new shell compiles before any large behavior copy begins.

Deliverable:

- buildable self-contained ColorCut-owned implementation shell

### Phase 3: Copy Activation, Close, And Plane Interaction

Objective:

Reproduce the basic Cut interaction model in the new tool.

Tasks:

1. Copy activability rules needed for object selection and full-instance checks.
2. Copy plane state, reset logic, and initial placement behavior.
3. Copy grabber setup and basic plane manipulation flow.
4. Copy close, reset, and cancel behavior, but rebind all identity assumptions to `ColorCutTool`.
5. Remove or rewrite any hardcoded references to `GLGizmosManager::Cut`.

Deliverable:

- new tool can open, manipulate a cut plane, and close cleanly without touching stock Cut code

### Phase 4: Copy The Panel And Basic Options

Objective:

Reach visible parity with the stock Cut panel structure.

Tasks:

1. Copy the panel layout needed for plane cut operation.
2. Copy keep-upper and keep-lower behavior.
3. Copy other stock options required for the initial parity target.
4. Rebind strings, help text, and titles to the new tool identity.
5. Add new ColorCut-specific sections only after the copied panel works.

Deliverable:

- ColorCut tool shows a functional cut panel derived from stock behavior

### Phase 5: Copy Execution Flow Into The New Implementation

Objective:

Make the new tool actually perform cuts using copied logic under ColorCut ownership.

Tasks:

1. Copy the request-building logic needed for supported operations.
2. Copy validation and warning flow needed before execution.
3. Copy the perform action pipeline into `ColorCutGizmoExecution` or equivalent.
4. Route supported paths into `ColorCutCoordinator` from the new implementation.
5. Preserve any required fallback behavior only if it is explicitly part of the parity target.

Deliverable:

- new tool performs a real cut from its own copied code path

### Phase 6: Extend To Additional Advanced Modes

Objective:

Add stock advanced behavior categories only after the basic copied tool is stable.

Tasks:

1. Decide whether connectors are in or out for v1.
2. Decide whether contour mode is in or out for v1.
3. Decide whether groove mode is in or out for v1.
4. Copy each mode one at a time into the new implementation.
5. Keep each advanced mode behind successful compile and manual smoke validation gates.

Deliverable:

- selected advanced cut behaviors reproduced in the ColorCut-owned fork

### Phase 7: Add ColorCut-Specific UI And Policy

Objective:

Start diverging intentionally from stock Cut once parity is good enough.

Tasks:

1. Add new ColorCut-only options.
2. Add new defaults optimized for ColorCut workflows.
3. Add new result labeling, color policies, or cap handling rules.
4. Add diagnostics, preview, or backend selection if needed.
5. Keep these additions isolated to the new implementation only.

Deliverable:

- a truly differentiated ColorCut tool built on a copied self-contained base

### Phase 8: Stabilize And Document Ownership

Objective:

Make ongoing maintenance practical once the fork exists.

Tasks:

1. Document which parts were copied from stock Cut.
2. Document that future stock Cut fixes are not automatically inherited.
3. Document where to port fixes intentionally when needed.
4. Add comments only where identity rebinding or divergence is easy to miss.
5. Update ColorCut docs to state that the new tool is an independent fork.

Deliverable:

- maintainable ownership model for the new copied implementation

## Progressive Task List For Full Autopilot Dispatch

This task list is ordered so an automation agent can work through it incrementally and stop at stable checkpoints.

### Task Group A: Registration And Skeleton

1. Add `ColorCutTool` to `GLGizmosManager::EType`.
2. Add manager string conversion and lookup support for `ColorCutTool`.
3. Create `GLGizmoColorCutTool.hpp` and `GLGizmoColorCutTool.cpp`.
4. Create `ColorCutGizmoImpl.hpp` and `ColorCutGizmoImpl.cpp`.
5. Add new source files to `src/slic3r/CMakeLists.txt` and any relevant colorcut build lists.
6. Add `toolbar_colorcut.svg` and `toolbar_colorcut_dark.svg`.
7. Build and confirm the new button appears.

### Task Group B: Manager Behavior Parity

1. Identify every `EType::Cut` special case in `GLGizmosManager.cpp`.
2. Convert those branches to explicitly include `ColorCutTool`, ideally through `is_cut_like_gizmo(EType)`.
3. Verify empty-click behavior, active plate behavior, highlight behavior, and drag behavior.
4. Verify the new tool does not break the stock Cut tool.

### Task Group C: Copy Core Plane Tooling

1. Copy the minimal state needed for plane placement and manipulation from `GLGizmoAdvancedCut` into `ColorCutGizmoImpl`.
2. Copy reset logic and initialization flow.
3. Copy hit testing and grabber interaction needed for the plane.
4. Rebind any stock-Cut-only assumptions to the new tool identity.
5. Build and smoke-test plane interaction.

### Task Group D: Copy Basic Panel UI

1. Copy the panel shell and layout used for the stock cut plane controls.
2. Copy keep-upper and keep-lower toggles.
3. Copy action buttons needed for the initial working path.
4. Add temporary logging or clear warnings if a copied branch is still stubbed.
5. Build and smoke-test panel interaction.

### Task Group E: Copy Execution Pipeline

1. Copy request assembly for the supported cut path.
2. Copy validation and unsupported-case messaging.
3. Copy perform action flow into ColorCut-owned execution code.
4. Call `ColorCutCoordinator` from the new implementation.
5. Ensure results apply correctly to the plater and selection state.
6. Build and smoke-test an actual cut.

### Task Group F: Advanced Behavior Parity

1. Copy connector support if required.
2. Copy contour support if required.
3. Copy groove support if required.
4. Copy serialization and restore only if the new tool needs it immediately.
5. Build and smoke-test after each advanced mode lands.

### Task Group G: Divergence For ColorCut

1. Add ColorCut-only controls.
2. Add ColorCut-oriented defaults.
3. Remove or hide stock options that do not fit the new tool.
4. Tighten ColorCut-specific validation and messaging.
5. Update docs after each meaningful divergence.

## Explicit Rules For The Implementation Agent

If this work is later dispatched to full automation, the implementing agent should follow these rules:

1. Treat `GLGizmoAdvancedCut` as a read-only reference unless a manager integration change absolutely requires a harmless include or registration adjustment elsewhere.
2. Do not refactor stock Cut internals to create sharing.
3. Prefer copying code into new ColorCut-owned files and then cleaning it up there.
4. Keep each phase buildable before moving to the next one.
5. Validate that stock Cut still behaves the same after each milestone.
6. Do not collapse the two tools back into a shared implementation during this effort.

## Risk Assessment

### Low Risk

- adding a second icon and gizmo registration
- creating new ColorCut-owned wrapper and implementation files
- adding manager branches for a second cut-like tool

### Medium Risk

- rebinding copied code that assumes its identity is `Cut`
- preserving plane interaction parity without dragging in unnecessary legacy complexity
- keeping the copied implementation buildable while behavior is transplanted in pieces

### High Risk

- copying all advanced modes in one pass instead of phasing them
- missing stock Cut assumptions embedded in close, restore, or execution paths
- underestimating how many manager and canvas behaviors implicitly treat Cut specially

## Recommendation

Given the requirement to preserve independence, the right plan is a controlled fork:

1. register a second gizmo button
2. create a new wrapper and ColorCut-owned implementation shell
3. copy stock Cut behavior into the new implementation in phases
4. reach working parity for the core path
5. then diverge with ColorCut-specific UI and policy

That is more maintenance than shared-controller reuse, but it is the correct tradeoff for this requirement because it avoids coupling the new tool to future stock Cut changes.

## Bottom Line

Yes, we can make a copy-based ColorCut tool.

The correct plan for this requirement is not to refactor the existing Cut tool. It is to fork the Cut gizmo behavior into a new ColorCut-owned implementation, register it as a second gizmo, and bring over functionality progressively until it becomes the independent base for future ColorCut work.