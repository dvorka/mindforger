# CAVE Semantic Memory: Questions & Implementation Decisions

Decisions taken **during implementation**, without asking, to keep the work moving.
Each one can be revisited. The approved design is in [SM_DESIGN.md](SM_DESIGN.md).

Legend: ❓ = open question for the author, ✅ = decision taken (can be revisited).
Open questions are also listed, with recommendations, in the [backlog](README.md#open-questions-for-the-author).

## Architecture

* ✅ **I1 — frames live in the model.** Each `Note` and `Outline` owns its `SemanticFrame`
  (its custom claims). This replaces a separate store keyed by IDs. As a result, N move,
  refactor and clone carry their semantics with no extra code. The `.cave` sidecar is the
  serialization of the O frame + the N frames + the foreign frames.
* ✅ **I2 — the "SemanticStore" seam is `CaveRepresentation`** (`load(Outline*)` /
  `save(Outline*)`), owned by `Memory`, next to the Markdown representation. The production
  backend replaces this class. The FE talks only to the `Semantics` facade.
* ✅ **I3 — `Semantics` facade** (owned by `Memory`): vocabulary, ID index, generated claims,
  incoming claims, identity assignment, open-world definition of unknown terms.
* ✅ **I4 — the vocabulary is a standalone light registry** (`SemanticVocabulary`), **not** an
  extension of `Ontology::RelationshipType`. `RelationshipType` holds a `const Color&` into the
  palette and the `Clazz` ownership hierarchy, and is almost unused. A value-type registry is
  simpler and testable. ✅ Keep them separate: nothing in MindForger uses `RelationshipType` for
  semantics, a merge would only add coupling.
* ✅ **I5 — definitions are discovered, not located.** Any N anywhere whose frame says
  `IS mf/verb` / `IS mf/attribute` / `IS mf/class` defines a term. The *Ontology* notebook
  (tag `mindforger-ontology`, D33) is only where **new** definitions go. In
  single-file mode, nothing is auto-created.
* ✅ **I6 — foreign frames.** Frames whose subject is neither the O nor one of its Ns
  (`person/alice HAS role: x`, orphans whose N was deleted externally, hand-written content)
  are kept and written back unchanged.

## Identity

* ✅ **I7 — the O CAVE ID** = the subject of the O frame in its `.cave` (authoritative once it
  exists). Otherwise `slug(file basename)`, and on a repository-wide collision
  `slug--<4-char Crockford hash of the path>`. The result is deterministic.
* ✅ **I8 — the N `id`** = 4 random Crockford Base32 characters, unique within the O. It is
  written as the **last** property of the `<!-- Metadata: ... -->` comment, so that older
  MindForger versions, whose lexer drops all properties after an unknown one, lose only
  the `id`.
* ✅ **I9 — fallback mapping.** When a frame's `mf/id` does not match any N (an older MF
  version or an external tool removed the `id:`), the frame is matched by `mf/name`. If that
  fails, the frame becomes a foreign (orphan) frame and is kept.
* ✅ **I10 — Markdown repositories** (no MF metadata is written) rely on the `mf/name` mapping.
* ✅ **I11 — identity on demand.** An N gets an `id` + CAVE ID when it gets custom claims
  **or** when it becomes the **object** of a relationship (it must be addressable). This
  extends D9. The target O is then saved too.
* ✅ **I12 — clone.** A cloned N/O copies the custom claims, but **not** the identity, which
  is re-assigned on save so that CAVE IDs stay unique. Relationships between the cloned Ns
  keep pointing to the originals.

## Format

* ✅ **I13 — value quoting.** Values containing `@ # ; "` or ending with `!` are written
  `"quoted"`, so `color: "#c62828"` (CAVE treats `#` as a tag). Values containing `"` use
  backticks.
* ✅ **I14 — unparsed lines.** Unknown indented lines (e.g. `WHEN`, `BECAUSE` qualifiers)
  are attached to the preceding claim and written right after it. Unknown top-level lines
  stay with the frame of the preceding claim. Lines before the first claim are kept as the
  file header.
* ✅ **I15 — the identity claims** (`IS mf/note|mf/notebook`, `HAS mf/id`, `HAS mf/name`) are
  generated on write and consumed on read. They are never shown as custom claims.

## UX

* ✅ **I16 — `QStandardItemModel`** instead of a custom `QAbstractItemModel`: groups are
  top-level items, and the read-only state is set per item. It is less code and has the
  same UX.
* ✅ **I17 — one `ClaimsPanel` class** serves both attributes and relationships, in edit and
  view modes (DRY). The differences are parameterized by kind.
* ✅ **I18 — incoming claims** cover custom claims of other Things **and backlinks** (`LINKED-FROM`,
  v1.1). The links of all descriptions are scanned once per index rebuild (part of the ~140 ms on
  24k Notes) and reused by `LINKS-TO` generated claims.
* ✅ **I19 — the incoming verb display:** the declared inverse (`DEPRECATED-BY`) if known,
  otherwise `← VERB`.

## Found during implementation

* ✅ **I20 — research correction.** Crockford Base32 of `1,000,000` is `ygj0`, not `Y40` as
  `SM_RESEARCH.md` says (31250·32 + 0 → digits 30,16,18,0). The tests assert `ygj0`.
* ✅ **I21 — claim order on save.** The writer groups each frame as `IS` claims, the `HAS` block,
  then the other relationships. A hand-written order that interleaves them is normalized
  (content is preserved).
* ✅ **I22 — "show generated" checkbox → *Generated* group** in both edit and view modes. One mechanism instead
  of two (DRY). Both modes show it **unfolded** (the author's call, 2026-12-22: the order Custom > Incoming >
  Generated is enough).
* ✅ **I23 — navigation only in view mode** (double-click / Enter on a row with an O/N target).
  In the editor, navigating away would lose unsaved edits.
* ✅ **I24 — object display.** Icon + O/N name. The CAVE ID is in the tooltip and in the
  completion list. A dimmed inline ID was dropped because it doesn't fit the narrow view pane.
* ✅ **I25 — shortcuts.** Ctrl+PgUp / Ctrl+PgDown switch the editor tabs. The proposed
  Ctrl+Shift+1/2/3 was not added (risk of conflicts). ✅ No other binding: switching to Attributes or
  Relationships now **focuses the quick-add line**, so Ctrl+PgDown + typing is the keyboard path.
* ✅ **I26 — verb combo** shows color swatches, but is **not grouped** by origin
  (MindForger / CAVE / user). ✅ Not wanted: the completer filters as you type, groups would only add
  scrolling.
* ✅ **I27 — verb hierarchy** (`EXTENDS` on verb definitions, §5.1) stays unused (YAGNI): no query or
  view needs it yet. The **class** hierarchy is used (v1.1): `X EXTENDS Y` claims and the `extends:`
  attribute of class definitions drive `?x IS class` and inherited templates.
* ✅ **I28 — `ON-SHELF` generated relationship** (§6) is deferred: shelves (`NotebookTree`) are not
  reachable from `Semantics` and no use case needs them yet.
* ✅ **I29 — l10n.** All new strings use `tr()`; the catalogs are updated by `make l10n` at release
  time (as for any other feature) - not on the feature branch to keep the diff reviewable.
* ✅ **I30 — performance.** Measured on 640 Notebooks / 24,535 Notes: index rebuild 140 ms after a
  save, view refresh ~200 ms once after a save (custom facts only), all 319k facts ~600 ms on the first
  query after a save, queries 5-120 ms (v1.1; v1.2 numbers in SM_DESIGN.md §16.3). Good enough for v1; the
  production backend indexes incrementally (backlog P-11).
* ✅ **I31 — the CAVE book** stays **local** (not committed): the PDF states no license and `doc` is a
  submodule. Link it from the docs instead: https://mirekrusin.com/cave/cave-book.pdf
* ✅ **I32 — Markdown repositories** (no MF metadata) have no N `id:`. Their mapping relies on
  `mf/name` (I9/I10), so an external rename there orphans the frame (kept as foreign, never lost).
  No re-attach action (YAGNI) until it happens in practice - the frame is plain text and can be renamed
  by hand.
* ✅ **I33 — CAVE source mode** is replaced by a simpler round trip: Copy as CAVE (row context menu)
  and **multi-line paste** into the quick-add line (v1.1) - subjects are dropped, attributes and
  relationships go to their tabs, identity claims are skipped. Covers copying claims between Notes,
  pasting from `.cave` files and from LLM chats, w/o a second editor to keep in sync.
* ✅ **I34 — URL values** (attribute with `http(s)://` value) open in the browser on double-click in
  view mode.

## v1.1: query, templates, backlinks

* ✅ **I35 — fact base levels.** Custom facts (cheap) for the taxonomy, templates and health of the viewed
  thing; generated facts of all O/Ns only when a query runs. Otherwise every view refresh after a save would
  cost ~600 ms on a 24k Notes repository.
* ✅ **I36 — query results are a table** w/ one column per variable plus up to 8 attribute columns of the
  first variable bound to O/Ns (most frequent first) - a "database view" of a class for free.
* ✅ **I37 — the dialog is non-modal** and keeps CAVE IDs (not pointers) in cells - O/Ns are resolved on use,
  so deleting a Note while the dialog is open is safe. Opening a result while an editor is open is refused
  w/ a status bar message (unsaved changes are never lost).
* ✅ **I38 — suggested queries are data driven** (classes, custom verbs and keys in use, `mf/missing` first if
  anything is missing) + two generic ones (modified this week, Notes w/o description). Ontology definition
  frames are excluded, they describe the vocabulary.
* ✅ **I39 — templates are fill-in rows**, not pre-filled values: a guessed default is worse than an empty
  value, because it looks like knowledge. Hints show allowed values, unit or datatype.
* ✅ **I40 — quick-add routing.** `VERB object` typed in Attributes goes to Relationships, `key: value` typed
  in Relationships goes to Attributes; a claim for a fill-in row fills it.
* ✅ **I41 — click-to-query.** Double click (or Find Similar) on an attribute, a class or a free entity runs
  the query for things sharing it; on an O/N it navigates as before.
* ✅ **I42 — builtin verbs** `REPLACES`, `DEPRECATES`, `OWNS`, `MENTIONS` (w/ reverses) and `EXPECTS` - the
  examples in the research use them, and reverses make incoming rows readable (`REPLACED-BY`, not `← REPLACES`).
* ❓ **I43 — query history** is kept for the session only. Persist it (and named saved queries) in the
  repository configuration?
* ❓ **I44 — templates of generated types** (`mf-type/action EXPECTS mf/deadline`) would work for MindForger Note
  types too - wanted?

## v1.2: extraction rules, suggestions, review

* ✅ **I45 — rule output is derived, not persisted** (replaces the proposed engine series + reconciler): list items,
  anchors, header grammar and link facts are computed like generated facts and cached per index refresh.
* ✅ **I46 — list item IDs** = `<item-class>/<slug(label)>`, Crockford hash suffix on a collision. Editing a label
  changes the ID; human claims on the old ID stay as a foreign frame (never lost).
* ✅ **I47 — `EXCLUDES`** excludes the named N only (grouping Notes have classified children); Shortcut Ns are not
  anchored.
* ✅ **I48 — suggestions carry no confidence**: a local model's number is not a probability; no auto-accept.
* ✅ **I49 — OpenAI structured outputs are non-strict**: strict mode rejects some schema keywords (`minItems`); every
  answer is validated against the vocabulary anyway.
* ✅ **I50 — the Ontology dialog is modal and it refuses changes while an editor is open**, Wingman results are discarded when
  an editor was opened meanwhile - an editor's save would overwrite the decisions.
* ❓ **I51 — custom checkbox states** (`[w]` planned) and status names (given/idea) for list items - wanted?

* ✅ **I52 — "semantic memory"** replaces "semantic layer" everywhere (docs, comments, the `.cave` header): facts and
  concepts distilled from Notes, in line with MindForger's Mind/memory naming.
* ✅ **I53 — one `SemanticTerm`** for verbs, attributes and classes: label, color, icon, example, description; the
  description is the first paragraph of the definition N text, `- value: description` lines describe enum values.
* ✅ **I54 — labels are display only**: claims, `.cave` files and queries keep names, so renaming a label never
  breaks anything.
* ✅ **I55 — the old Ontology is upgraded in place**: new keys are optional, the legacy "Defined automatically…"
  text is ignored, nothing has to be regenerated (deleting the Ontology would lose templates, hierarchy and values).
* ✅ **I56 — `subject-class`/`object-class` never block**: open world - a misfit is a warning, completion offers
  fitting objects first.
* ❓ **I57 — Ontology overview inside the Ontology Notebook view** (instead of the View > Ontology dialog) - wanted?
* ✅ **I58 — one UI vocabulary** (D25, [glossary](SM_GLOSSARY.md)): *Relationships* tab w/ *Relationship · To*
  columns, *Attributes* tab w/ *Attribute · Value*, the Ontology dialog says *relationship*, the Ontology section is
  *Relationships*.
  CAVE syntax, `.cave` files and the code keep *verb*.
* ✅ **I59 — standard hardware is an RTX 4070 12 GB** (D27): the CPU-only laptop is the weakest case; prototypes run
  there, designs are not cut down for small CPU models.
* ✅ **I60 — Ask: Wingman writes, MindForger answers** (D28): one structured request (queries + why), validation by
  the parser and the vocabulary, one retry w/ the errors - no tool calling yet (W4, backlog P-8).
* ✅ **I61 — Ask examples are generated from the user's data** (the most used class, relationship + target, enum value,
  Notebook): w/ a grammar only, `qwen3.5:2b` answered 1 of 5 questions, w/ the examples 5 of 5.
* ✅ **I62 — "nerd" vs. normal UI wording**: source strings use the nerd vocabulary (Mind, Recall, Remember),
  `mindforger_en.ts` translates them for the normal one (Knowledge, Find, Save). Every new string w/ a nerd word needs
  a translation there - *Recall by Semantics* is *Find by Semantics*.
* ✅ **I63 — classes are `cls/<name>`** (D29): one namespace w/ Notebooks and Notes was a source of confusion, e.g. the
  Ontology Notebook w/ `IS ontology` was an instance of itself. The prefix is shown, not hidden - hiding it would keep
  the file unambiguous, but the user unsure.
* ✅ **I64 — only things get a kind icon in query results**: a column is a thing if its variable is a subject, an object
  of a relationship or a value of a `ref` attribute; other attribute values are plain text.
* ✅ **I65 — a deleted Ontology Notebook is not replaced silently** (D34): the next saved claim would create an empty one
  and hide that user's customizations are in limbo.
* ✅ **I66 — Restore copies the file from limbo** instead of moving it: whatever happens, the original is safe.
* ✅ **I67 — uncertain claims wait, they are not matched by the best guess** (D36): a wrong guess is invisible, a question
  is not. Matching by a unique name stays, because older MindForger versions drop ids on save.
* ✅ **I68 — a shared ID means none of the copies** (D36): keeping it for the older or the first file would be a guess too,
  modification times do not survive Git or a sync tool.
* ❓ **I69 — deciding more references at once** (e.g. 40 Notes w/ the same names after an old version saved the file) - wait
  for a real case.
