# M5. Shots from Shared Assets

Milestone 5 of the [production suite roadmap](../ProductionSuite.md). A shot refers to published
assets rather than holding copies of them, and keeps its own overrides of their values. Assets are
published as numbered versions, and a resolver turns an asset and a version into a file. A
production of more than one shot cannot be organised without this.

- **Gated by**: how a scene is composed. Where an asset's versions live.
- **Needs**: [M2](../completed/m02-Materials.md), so a published asset carries its look.
- **Leads to**: [M9](m09-Layout.md), [M11](m11-ScenesAtScale.md), and the pipeline command
  line's half of [M16](m16-FarmJobs.md).

## What exists

- **A project is a directory with a manifest.** `store::Project` in
  [vertical3d/src/store/Project.cxx](../../../vertical3d/src/store/Project.cxx) makes
  `project.json` and the directories `scenes/`, `assets/`, `cache/`, `renders/` and `autosave/`.
  The manifest lists the project's scenes by relative path.
- **A scene is one SQLite document.** Its tables hold items, curves, geometry and materials as
  rows with JSON payloads, each with a type version. [editor/Files.md](../../editor/Files.md)
  describes the layout.
- **Import is a copy.** `editor::importScene()` in
  [vertical3d/src/scene/exchange/Import.h](../../../vertical3d/src/scene/exchange/Import.h) turns a
  glTF or USD file into items in the document, as one undoable change. No item refers to another
  file. A material names its images by their whole paths, and an import writes the images a file
  holds within itself to `assets/textures/`.
- **Geometry and materials are shared within one document.** Mesh items refer to a `geometry`
  record by id, and to a material by its UUID, which it keeps through a save.
- **The only versions are format versions**: the manifest's, the schema's and each row's. There
  is no publish and no asset version.
- **Asset lookup is by root directory.** `api/asset`'s
  [Manager.h](../../../api/asset/Manager.h) finds a name in an ordered list of directories.
  moya's Hydra delegate opens a USD stage with USD's default resolver.
- **The command-line tools** are `moya`, `vertical3d-headless` and `imagetool`. None publishes or
  resolves.

[ADR-0100](../../adr/editor/0100-editor-a-project-is-a-directory-with-a-manifest.md),
[ADR-0101](../../adr/editor/0101-editor-a-scene-document-is-a-sqlite-database.md) and
[ADR-0218](../../adr/editor/0218-editor-shared-geometry-is-a-record-mesh-items-refer-to.md)
decide the project, the document and shared geometry.

## What it needs

- **References**: an item that names a published asset and its version, and brings its items into
  the shot without copying them.
- **Overrides**: a value the shot changes on a referenced item, kept in the shot's document.
  Undo covers overrides, and the views show which values are overridden.
- **Publishing**: an asset frozen as a numbered version, written as USD beside the editor's own
  document.
- **A resolver** from an asset and a version to a file, shaped like USD's resolver and
  OpenAssetIO's, with a manager that reads the project directory's versions.
- **moya resolves the same references**, through the `SceneTranslator`, the RIB export and its
  Hydra delegate.
- **The pipeline command line**: publish a version, list versions, and resolve a reference.
- **Script commands** for the same, so a headless run can publish and resolve.

## Decisions

- **How a scene is composed**: references and overrides in the editor's document, or USD layers
  as the document. The [survey](../ProductionSuiteSurvey.md#composition-and-evaluation) points to
  the first, with USD as the format a published asset is written in.
- **Where an asset's versions live**: files on disk named by convention, a tracker reached
  through OpenAssetIO, or both behind one resolver. The
  [survey](../ProductionSuiteSurvey.md#production-tracking-and-asset-management) points to both
  behind one resolver.

## Done when

The street, the cat and the robot are published, and two shots reference them. An override in one
shot leaves the other unchanged. A new version of the robot reaches both shots, but a shot pinned
to the old version keeps it.
