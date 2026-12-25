# MindForger Semantic Memory @ CAVE: Design & Plan

* Status: **v1.4 IMPLEMENTED** - Ask in natural language ([§18](#18-v14-ask-questions-in-natural-language)) and
  v1.3 Ontology as documentation ([§17](#17-v13-ontology-as-documentation)) on top of v1.2
  extraction rules, Wingman suggestions and review ([§16](#16-v12-extraction-rules-suggestions-review)) and v1.1 semantic query, class templates, backlinks ([§15](#15-v11-semantic-query-class-templates-backlinks))
  (decisions in [§13](#13-decision-log), progress in [§14](#14-implementation-checklist),
  implementation decisions in [SM_QUESTIONS.md](SM_QUESTIONS.md); **open questions, pending work and vision** are
  consolidated in the [backlog](README.md#backlog-open-questions-pending-work-vision))
* Branch: `feat-1616/cave-semantics`
* Input: [SM_RESEARCH.md](SM_RESEARCH.md)
* Reference: [CAVE book](../aac/cave/cave-book.pdf) ([text version](../aac/cave/cave-book.txt) for grep),
  especially Chapter 30 (Syntax Card).
* Principle: **CAVE is inspiration, not dogma.** We follow its syntax where it helps
  (Git-friendly plain text, hand-writable, CLI interop later) and depart from it where
  MindForger needs something else. Every departure is listed in [§12](#12-departures-from-cave).

---

## 1. Goals and Non-goals

### Goals (this feature)

1. Every Notebook (O) and Note (N) can have **attributes** (`price: 10000 CZK`) and
   **relationships** (`DEPRECATES ml/old-rmse`).
2. Edit them in the O/N **editor**, in new **Attributes** and **Relationships** tabs next to the
   **Description** tab.
3. See them **read-only** in **view** mode, with navigation to the target O/N.
4. Show **generated** relationships and attributes, computed from what MindForger already knows
   (parent/child, tags, type, links, timestamps, ...), alongside the user's **custom** ones.
5. **Open world**: the user can type any verb, attribute key or class. Unknown ones are offered
   for creation, the way tags work today.
6. Verbs, classes and attribute keys are **defined in an ontology Notebook** (colors, inverse
   verb, hierarchy, datatype, ...). MindForger dogfoods its own semantic memory to describe it.
7. Semantic data is stored **next to the Markdown file**: `ml.md` → `ml.cave`.

### Strategy

* **Frontend: production quality now.** Final widgets, keyboard UX, l10n, look and feel.
* **Backend: simplified now.** An in-memory model, a small CAVE subset parser and writer,
  and a whole-file rewrite on save. It sits behind an interface (`SemanticStore`) so the
  production backend (append-only log, compaction, index, queries) can replace it later
  without changes to the FE.

### Non-goals (this feature)

* ~~Queries~~ (a CAVE-Q subset is in v1.1, see §15), rules, derivation, solver, CAVE CLI/MCP integration.
* Embeddings / proximity graph (research §"Manual embedding modelling").
* Chat interface / PEFT LLM.
* Belief history and confidence in the UI beyond a simple optional column.
* Closed (permission-guarded) taxonomies. v1 is open world only. The `mode: closed` attribute
  is reserved.

---

## 2. Terminology

Defined in the [glossary](SM_GLOSSARY.md), the single source of terms and naming rules. In short: the UI says
**relationship / attribute / class / to**, CAVE syntax and the code say **verb / key / class / object** (D25);
O / N abbreviate Notebook / Note in the technical documents.

---

## 3. Storage: the `.cave` sidecar file

### 3.1 Location

```
memory/ai/ml.md      <- Markdown (unchanged, except the optional N id, see §4)
memory/ai/ml.cave    <- semantic frames of the O and all of its Ns
```

* One sidecar file per O. It holds the O frame and the frames of all of its Ns.
* A sidecar is created only when the O or one of its Ns has a **custom** claim
  (generated claims are not persisted), so repositories without semantics stay unchanged.
* This works for all repository types (MindForger repo, Markdown repo, single file).
* The file is Git friendly: deterministic ordering and a stable layout, so diffs stay small.

### 3.2 Format (CAVE subset, written by MindForger)

```cave
; MindForger semantic memory (CAVE)

ml IS mf/notebook
ml HAS
  mf/name: "Machine Learning"
  price: 10000 CZK
  owned-since: 2026-12-20
ml USES ai
ml DEPRECATES old-ml        ; superseded by this notebook

ml/rmse IS mf/note
ml/rmse IS cls/regression-metric      ; a class is always explicit (§19)
ml/rmse HAS
  mf/name: "RMSE: Root Mean Squared Error"
  mf/id: y10
  direction: lower-is-better
  symbol: "RMSE" #ui:hidden
ml/rmse LIKE ml/mae @ 80%
ml/rmse USES person/alice @src:standup
```

Writer rules (deterministic output):

1. File header comment.
2. O frame first, then N frames in **document order** of the Ns in the `.md`.
3. Within a frame: the `IS` claims, then a `HAS` prefix block (identity keys `mf/*` first,
   then user keys in user order), then relationships in user order.
4. A `HAS` block is used when the frame has 2 or more attributes. A single attribute uses
   a one-line claim.
5. Values are quoted with `"..."` when they contain a space or a CAVE special character
   (`@ # ; :`), except number+unit values such as `10000 CZK`, which stay bare.

Reader (simplified BE) accepts:

* single-line claims, with `@context`, `#tag[:value]`, `@ N%`, `!` and `; comment`;
* the prefix block `subject HAS` + indented `key: value` lines;
* the continuation block `subject VERB` + indented objects, and indented `VERB object` lines;
* full-line comments, which are **preserved** if attached to a claim (CAVE attaches a
  `;` comment block directly above a claim to that claim);
* unknown constructs (queries, rules, `WHEN`, trajectories, ...): kept verbatim as
  **opaque lines** and written back unchanged, so hand-written content is never lost.

### 3.3 Write strategy (simplified BE vs. production BE)

| | v1 simplified BE | production BE (later) |
| --- | --- | --- |
| Write | rewrite the whole `.cave` on O save (the same moment `.md` is written) | append-only claims, retraction `@ 0%`, compaction after N writes (research axiom) |
| Read | parse on O load, eager | indexed, lazy |
| Index | in-memory maps per O, plus a global map of the incoming claims | persistent index (SQLite / custom) |
| History | none (Git is the history) | belief history per claim |

---

## 4. Identity: CAVE IDs and mapping to O/N

This is the hardest problem (research §"[m2cave] human friendly IDs"):

* An O is identified by its **file path**, which is stable because MindForger never renames
  or moves files, but it is ugly.
* An N is identified by `outline-path#mangled-name`, which **breaks on rename** and
  **clashes** when two Ns share a name.

### 4.1 CAVE ID scheme (DECIDED, D2: short IDs)

| Thing | CAVE ID | Example |
| --- | --- | --- |
| O | `<slug(file basename)>` | `ml` |
| O, colliding slug | `<slug>--<crockford32>` | `ml--y40` |
| N | `<o-id>/<slug(N name)>` | `ml/rmse` |
| N, colliding slug | `<o-id>/<slug>--<crockford32>` | `ml/rmse--y10` |
| class | `cls/<name>` (§19) | `cls/laptop` |
| MindForger vocabulary | `mf/<name>` | `mf/note`, `mf/name` |
| free entity | anything CAVE allows | `person/alice` |

* Slug: lowercase, ASCII-folded (`Strojové učení` → `strojove-uceni`), non-alnum → `-`,
  max 32 characters.
* The Crockford Base32 suffix is added **only to resolve collisions** (research proposal).
* `cls`, `mf` and `mf-type` are reserved: a Notebook `mf.md` gets `mf--<crockford32>`.
* An O ID is unique **repository-wide** and is resolved by a registry built at load time.
  An N ID is unique within its O.
* An ID is **assigned once and then stays the same**: renaming an N in MindForger does not
  change its CAVE ID. The user may rename CAVE IDs explicitly (an ID refactoring that updates
  all `.cave` files). Refactoring is phase 6.

### 4.2 Mapping a frame to an N: the crucial decision

When `ml.cave` is loaded, MindForger has to find which N each frame `ml/rmse` belongs to.

* ✅ **Option A (DECIDED, D1): a stable N id in the Markdown metadata.**
  MindForger already writes `<!-- Metadata: type: Note; created: ...; -->` after each
  section header. Add `id: y10;` (Crockford Base32, unique within the O) the first time an
  N gets a semantic frame. The `.cave` frame carries `mf/id: y10`.
  → The mapping survives renames (in MindForger **and** in external editors), duplicate
  names and reordering.
  ⚠️ This changes the `.md` files of Ns that have semantics, by one small key.
* ❌ Option B (rejected): no change to `.md`; match by `mf/name` (+ `mf/line` as a tiebreaker).
  A rename inside MindForger is handled, because the frame is attached to the `Note*` in
  memory and is saved with the new name. An **external** rename or a duplicate name
  produces an **orphan frame**, which is shown in an "Orphaned semantics" list for manual
  re-attachment.

An O needs no id: the `.cave` sidecar is matched to its `.md` by file name.

---

## 5. Ontology: verbs, classes, attribute keys

### 5.1 The ontology Notebook

The ontology is a regular MindForger Notebook, so it is browsable, searchable, linkable and
versioned like any other knowledge. DECIDED (D4, D33): exactly one Notebook w/ tag `mindforger-ontology`
(by default `memory/mindforger-ontology.md` + `.cave`, any file name works - see §20):

```
Ontology                       (O)
├── Relationships              (N, depth 1)
│   ├── DEPRECATES             (N)  ; one N per relationship (CAVE verb)
│   ├── LIKE
│   └── ...
├── Classes                    (N)
│   ├── regression-metric
│   └── ...
└── Attributes                 (N)
    ├── price
    ├── id/uuid
    └── ...
```

The N **text** is the human documentation of the term (its first paragraph is the description, see §17).
The **semantics** of the definition are the N's own frame in the `.cave` file of the Notebook, which is the dogfooding part
(the full schema of definition keys is in §17):

```cave
ontology/used-for IS mf/verb
ontology/used-for HAS
  verb: USED-FOR
  label: used for
  reverse: EMPLOYS
  reverse-label: employs
  color: "#2e7d32"
  object-class: ml-task
  transitive: false

ontology/price IS mf/attribute
ontology/price HAS
  key: price
  datatype: money       ; text | number | quantity | money | date | datetime | bool | enum | ref | url | color | emoji | class
  unit: CZK
  multiple: false

ontology/loss-function IS mf/class
ontology/loss-function HAS
  class: loss-function
  label: loss function
  icon: 📉
  extends: objective-function
```

Planned (backlog P-10): a load-time projection to standard CAVE, so the CAVE CLI understands the vocabulary:
`DEPRECATES IS verb` and `DEPRECATES REVERSE DEPRECATED-BY`.

### 5.2 Built-in vocabulary (shipped, not deletable, can be styled)

As built (`SemanticVocabulary::reset()`; builtin and generated terms ship descriptions - §17):

* **CAVE standard verbs**: `IS`, `HAS`, `EXTENDS`, `ALIAS`, `LIKE`, `NEEDS`, `USES`,
  `YIELDS`, `ENABLES`, `BLOCKS`, `CONTAINS`, `PRECEDES`, `CAUSE`, `FIX`, `BECOMES`,
  `EXCEEDS`, `VS`, together with their standard inverses (`USED-BY`, `PART-OF`, ...).
* **Common verbs** (v1.1, v1.2): `REPLACES`, `DEPRECATES`, `OWNS`, `MENTIONS`, `EXCLUDES` (anchors), `EXPECTS` (templates).
* **MindForger generated verbs** (used only by generated claims; the user cannot write them):
  `IN` / `HAS-NOTE`, `CHILD-OF` / `PARENT-OF`, `NEXT` / `PREVIOUS`, `LINKS-TO` / `LINKED-FROM`,
  `HAS-INSTANCE`. Tags are attributes (`HAS tag: x`, D6), MindForger types are classes (`IS mf-type/action`).
* **MindForger generated attribute keys** (`mf/*`): `mf/name`, `mf/id`, `mf/path`,
  `mf/created`, `mf/modified`, `mf/read`, `mf/reads`, `mf/revision`, `mf/progress`,
  `mf/deadline`, `mf/importance`, `mf/urgency`, `mf/description-length`, `mf/missing` (§15.3),
  `mf/domain`, `mf/attachment`, `mf/broken-link` (§16).
* **Builtin attributes**: handy ones (`price`, `url`, `owner`, `alias`, ...), extraction rules (§16.2) and the keys of
  definition frames (§17.1).
* The registry is standalone (I4): the existing `Ontology::RelationshipType` was **not** extended - nothing in
  MindForger used it for semantics and a merge would only add coupling.

### 5.3 Open world: adding an unknown verb, key or class

The behavior is the same as tags: the completer offers the known items, and anything else can
be typed.

1. The user types `IS-CHEAPER-THAN` in the verb cell. It is unknown, so it is shown in
   *italics* and the tooltip reads "New relationship - it will be added to the Ontology on save".
2. On **save**, MindForger normalizes the verb (uppercase, spaces → `-`) and creates an N
   `IS-CHEAPER-THAN` under *Ontology / Relationships* with a default color from the palette, no
   inverse, the first use as its `example` and a hint for the author (v1.3, §17).
3. The user can later open that N to describe it and set the label, color, inverse, ... (§17).
4. Attribute keys and classes work the same way; `children-are: <class>` defines its class too (§16.4).

---

## 6. Generated claims

These are computed on the fly from the model. They are never persisted in v1 (they would
duplicate `.md` and create diff noise). A later "Export full CAVE" can write them out for
CAVE CLI interop.

| Source in model | N generated claims | O generated claims |
| --- | --- | --- |
| class | `IS mf/note` | `IS mf/notebook` |
| type (`NoteType` / `OutlineType`) | `IS mf-type/action` | `IS mf-type/grow` |
| structure | `IN ml`, `CHILD-OF ml/scorers`, `PARENT-OF ...`, `PREVIOUS ...`, `NEXT ...` | `HAS-NOTE ...` (top level only); `ON-SHELF ...` deferred (I28) |
| tags | `HAS tag: regression` | same |
| Markdown links to O/N in the description | `LINKS-TO ml/mae` | same |
| metadata | `HAS mf/name: ...` (v1.4: `?x HAS mf/name ~ solar`), `mf/created`, `mf/modified`, `mf/reads`, `mf/revision`, `mf/progress`, `mf/deadline` | + `mf/importance`, `mf/urgency`, `mf/path` |
| templates (v1.1) | `HAS mf/missing: direction` | same |
| extraction rules (v1.2, derived) | `mf/domain`, `mf/attachment`, `mf/broken-link`; header grammar (`abbreviation`, `expansion`, `alias`, `ALIAS`); anchors (`IS class`, `children-claim`); `MENTIONS` list items | `mf/domain`, ... |

---

## 7. Frontend: edit mode

> **As built** - the mockups below are the approved design; where the implementation differs:
> `QStandardItemModel` instead of a custom model (I16); one `ClaimsPanel` for both tabs and both modes (I17);
> `Ctrl+PgUp/PgDn` switch tabs, no `Ctrl+Shift+1/2/3`, the quick-add line gets the focus (I25); the verb combo is
> not grouped by origin (I26); objects show the icon of their kind (📓/📝/🏷/..., §19.3), the icon of their class and the name, the CAVE ID is in the
> tooltip (I24, §17); `bool` values use a true/false combo, `color`/`emoji`/`class` values have their own editors
> (§17); navigation is view-mode only (I23); URLs open on double click in view mode (I34); the CAVE source mode is
> replaced by Copy as CAVE + multi-line paste into the quick-add line (I33). Terms show their Ontology look
> (label in view mode, color chip, description tooltip, §17.3). Column headers are *Attribute · Value* and
> *Relationship · To*, quick-add placeholders show examples (`price: 10000 CZK`, `USES ml/mse`) - D25.

### 7.1 Tabs in the N editor and the O header editor

Today `NoteEditView` = `EditNamePanel` + `NoteEditorView` + `EditButtonsPanel`.
The new layout replaces the middle with a `QTabWidget`, using `tabPosition = South`
so the name panel stays on top and the tabs sit close to the buttons:

```
┌─ Note: [ RMSE: Root Mean Squared Error                                         ] ─┐
│ ┌──────────────────────────────────────────────────────────────────────────────┐ │
│ │ RMSE is the square root of the mean of squared errors...                     │ │
│ │                                                                              │ │
│ │ $$ RMSE = \sqrt{\frac{1}{n}\sum (y_i - \hat{y}_i)^2} $$                      │ │
│ │                                                                              │ │
│ └──────────────────────────────────────────────────────────────────────────────┘ │
│  ╭─────────────╮╭───────────────────╮╭───────────────────────╮                   │
│  │ Description ││ Attributes (3/11) ││ Relationships (2/3/4) │                   │
│  ╰─────────────╯╰───────────────────╯╰───────────────────────╯                   │
│                                   [ Properties ] [ Remember ] [ Remember & Leave ] [ Cancel ] │
└──────────────────────────────────────────────────────────────────────────────────┘
```

* The tab labels show **counts by origin** - `Attributes (custom/generated)` and
  `Relationships (custom/generated/incoming)`, the same as in the view mode - so the user sees
  there is something there without switching tabs.
* The same `QTabWidget` is added to `OutlineHeaderEditView`.
* Shortcuts (proposal; the existing bindings must be checked for conflicts):
  `Ctrl+Shift+1/2/3` switch tabs, and `Ctrl+PgUp/PgDn` cycles them (the native `QTabWidget`
  behavior).
* **Remember** saves the description and the custom claims together, so they stay in sync.
  **Cancel** discards changes in all tabs. A modified tab gets a `●` dirty marker.

### 7.2 Attributes tab

```
╭ Attributes ──────────────────────────────────────────────────────────────────────╮
│ [ price: 10000 CZK                                         ] [ + Add ]  ⓘ        │  <- quick-add line
│                                                                                  │
│ ┌───────────────────┬──────────────────────────────┬──────────────┬───────────┐ │
│ │ Key               │ Value                        │ Context      │ Comment   │ │
│ ├───────────────────┼──────────────────────────────┼──────────────┼───────────┤ │
│ │ ▾ Custom (3)                                                                │ │
│ │   price           │ 10000 CZK                    │              │ new bike  │ │
│ │   owned-since     │ 2026-12-20            [📅]   │              │           │ │
│ │   ✱ warranty      │ 24 mo                        │ @src:invoice │           │ │  <- ✱ new key (italics)
│ │ ▾ Generated (11)                                                 🔒          │ │  <- unfolded, greyed
│ └─────────────────────────────────────────────────────────────────────────────┘ │
│ [ − Remove ]  [ ↑ ]  [ ↓ ]                         ☐ Show advanced columns      │
╰──────────────────────────────────────────────────────────────────────────────────╯
```

**Widget: `QTreeView` + custom `QAbstractItemModel` with 2 groups.** A tree is used rather
than a plain table so that *Custom* and *Generated* can live in one view, and *Generated* can be
collapsed (it is unfolded by default). A plain table with a filter toggle hides the generated data too well;
two separate tables waste vertical space.

* **Quick-add line** (`QLineEdit` + `QCompleter` over the known keys): typing
  `price: 10000 CZK` and pressing Enter parses the text into a row. This is the fastest
  keyboard path and mirrors `EditTagsPanel`. The ⓘ tooltip shows the syntax:
  `key: value [@context] [#tag] [; comment]`.
* Inline editing (`QStyledItemDelegate` per column):
  * **Key**: an editable `QComboBox` with a `QCompleter` (`MatchContains`, case insensitive)
    over the ontology attribute keys. Unknown keys get ✱ and italics. Keys are normalized
    to kebab-case. Scoped keys (`id/uuid`) are allowed.
  * **Value**: the editor depends on the **datatype from the ontology** (§5.1):
    `date` → `QDateEdit` with a calendar popup; `bool` → checkbox; `enum` → `QComboBox`;
    `number`/`quantity`/`money` → `QLineEdit` with a validator for `number [unit]`;
    `ref` → the object picker from §7.3; `url` → `QLineEdit`, Ctrl+click opens it;
    unknown → plain `QLineEdit`.
  * **Context / Tags / Confidence** (shown with "Show advanced columns"): `@ctx`, `#tag`
    and a `QSpinBox` for the confidence (0–100 %, empty = unspecified).
  * **Comment**: `QLineEdit`.
* Multiple values per key are allowed (`tag: ai`, `tag: ml`). An `multiple: false` key gets a
  warning icon on its duplicates.
* Keys: `Del` removes the row, `Alt+↑/↓` moves it, `Enter`/`F2` edits it, and `Ctrl+Enter`
  in the quick-add line adds the row (the same as the tags panel).
* **Generated** rows are read-only and greyed, with a 🔒 icon on the group. Right-click →
  "Copy as CAVE".

### 7.3 Relationships tab

```
╭ Relationships ───────────────────────────────────────────────────────────────────╮
│ [ DEPRECATES ml/mse                                        ] [ + Add ]  ⓘ        │
│                                                                                  │
│ ┌──────────────────┬─────────────────────────────────────────────┬─────────────┐ │
│ │ Verb             │ Object                                      │ Context     │ │
│ ├──────────────────┼─────────────────────────────────────────────┼─────────────┤ │
│ │ ▾ Custom (2)                                                                 │ │
│ │  ■ DEPRECATES    │ 📝 MSE: Mean Squared Error   ml/mse        │             │ │
│ │  ■ ✱ IS-CHEAPER… │ ◌ person/alice                             │ @ 80%       │ │
│ │ ▸ Incoming (1)                                                       🔒      │ │
│ │  ■ USED-BY       │ 📓 Regression Toolkit        regression    │             │ │
│ │ ▸ Generated (6)                                                      🔒      │ │
│ │  ■ IN            │ 📓 Machine Learning          ml            │             │ │
│ │  ■ CHILD-OF      │ 📝 Scorers                   ml/scorers    │             │ │
│ │  ■ LINKS-TO      │ 📝 MAE: Mean Absolute Error  ml/mae        │             │ │
│ └──────────────────────────────────────────────────────────────────────────────┘ │
│ [ − Remove ] [ ↑ ] [ ↓ ]  [ Pick Notebook… ] [ Pick Note… ]  ☐ Advanced columns  │
╰──────────────────────────────────────────────────────────────────────────────────╯
  ■ = verb color from the ontology; kinds of things and their legend: §19.3
```

**Widget: the same `QTreeView` pattern, with 3 groups:** *Custom* (editable),
*Incoming* (read-only, shown through the inverse verb) and *Generated* (read-only).

* **Verb delegate**: an editable `QComboBox` whose items carry a color swatch (`■`) from the
  ontology and are grouped (MindForger / CAVE standard / user). It uses a `QCompleter`.
  Typed text is uppercased live. An unknown verb gets ✱ and is created on save (§5.3).
  Generated verbs are not offered.
* **Object delegate**: a `QLineEdit` with a `QCompleter` over **all O/N CAVE IDs and display
  names** ("MSE: Mean Squared Error — ml/mse"). The match is fuzzy and runs on both the
  name and the ID. Free text that matches nothing is accepted as a **free entity**
  (`person/alice`), which is the open-world part.
  * **Pick Notebook… / Pick Note…** reuse the existing `FindOutlineByNameDialog` and
    `FindNoteByNameDialog`, so the user does not need to know the IDs.
  * The display: icon + display name + dimmed CAVE ID. A dangling ID (target deleted) is
    shown in red with a ⚠ tooltip.
* Quick-add line: `VERB object [@ctx] [#tag] [@ N%] [; comment]`.
* Double-click on the object of a **read-only** row (Incoming/Generated), or Ctrl+click on any
  row, **navigates** to the target O/N.

### 7.4 Why these Qt widgets

| Need | Widget | Why |
| --- | --- | --- |
| list of claims with groups | `QTreeView` + `QAbstractItemModel` | collapsible Custom/Generated/Incoming groups, inline editing, sorting, keyboard navigation, scales to hundreds of rows |
| open-world choice of verb/key | editable `QComboBox` + `QCompleter` | offers the known items and accepts new ones; the same mental model as tags |
| object reference | `QLineEdit` + fuzzy `QCompleter` + picker dialogs | thousands of Ns are too many for a combo; the existing find dialogs are already familiar |
| typed values | per-datatype delegates (`QDateEdit`, `QCheckBox`, ...) | fewer typos, validated input |
| keyboard-first entry | the quick-add `QLineEdit` that parses CAVE | power users type one line and are done |
| a later power-user mode | a "CAVE source" toggle (a `QPlainTextEdit` + highlighter, round trip) | edit the raw claims of the frame; **phase 7, optional** |

---

## 8. Frontend: view mode

### 8.1 Options considered

| Option | Pros | Cons |
| --- | --- | --- |
| **A. Tabs next to Associations** in the bottom pane of `OutlineViewSplitter` (left column, under the outline tree): `Associations · Attributes · Relationships` | the HTML width stays intact; the same mental model and tab names as the editor; works for O and N alike; reuses the existing pane and its toggle | the left column is narrow, so long values get elided (a tooltip shows the full value) |
| B. A side panel to the right of the N HTML | lots of room; always visible | steals width from reading, which is the main activity; one more splitter to manage |
| C. Rendered **inside** the HTML (a compact "fact box" under the title, like tags today) | beautiful; also visible in HTML export | no interaction (sorting, navigation through Qt), regeneration on every change, CSS work per theme |

### 8.2 DECIDED (D3): A, plus an optional compact C

```
┌ Outline tree ─────────────────────┬ Note view ──────────────────────────────────┐
│ ▾ Machine Learning                │  RMSE: Root Mean Squared Error              │
│   ▾ Scorers                       │  #regression #best                          │
│      RMSE: Root Mean Squared Error│  price: 10000 CZK · direction: lower-is-…  │ <- C (optional, 1 line)
│      MAE: Mean Absolute Error     │                                             │
│      R²                           │  RMSE is the square root of ...             │
├───────────────────────────────────┤                                             │
│ ╭Associations╮╭Attributes╮╭Rels 3╮│                                             │
│ ├────────────┴┴──────────┴┴──────┤│                                             │
│ │ ■ DEPRECATES   MSE             ││                                             │
│ │ ■ USED-BY      Regression Tk   ││                                             │
│ │ ■ IN           Machine Learn…  ││                                             │
│ │ ☐ show generated               ││                                             │
│ └────────────────────────────────┘│                                             │
└───────────────────────────────────┴─────────────────────────────────────────────┘
```

* The bottom pane becomes a `QTabWidget`. *Associations* is the existing
  `AssocLeaderboardView`; *Attributes* and *Relationships* are read-only variants of the
  editor views (the same models, with editing disabled and generated rows in an unfolded
  *Generated* group after *Incoming* - I22; the same in the editor).
* The pane is shown when **any** tab has content, or when associations are enabled.
  *Associations* is hidden unless Mind is thinking (it would be always blank).
  The tab badges show the counts by origin: `Attributes (custom/generated)`, e.g. `(2/11)`, and
  `Relationships (custom/generated/incoming)`, e.g. `(2/3/4)`; tooltips explain the numbers.
* Double-click on a relationship navigates to the target O/N.
* The optional C: a single line with the first K custom attributes under the tags in the
  HTML, enabled by a configuration option (default **off** in v1).

---

## 9. Architecture

> As built. The original proposal had a separate `SemanticStore` keyed by IDs; the implementation
> keeps frames **in the model** instead (see I1–I3 in [SM_QUESTIONS.md](SM_QUESTIONS.md)).

### 9.1 Library

```
lib/src/model/semantic_frame.h                          CaveClaim + SemanticFrame (owned by Note and Outline)
lib/src/mind/semantics/cave_id.h/.cpp                   slug, Crockford Base32, verb/key/entity normalization
lib/src/mind/semantics/semantic_vocabulary.h/.cpp       verbs, attribute keys, classes: builtin, generated, defined, used
lib/src/mind/semantics/semantics.h/.cpp                 FACADE: IDs (assigned + provisional), resolve, dangling,
                                                        custom/generated/incoming rows, entities, identity assignment,
                                                        commit (normalize + identity + open world definitions),
                                                        fact base, class taxonomy, expectations (templates), backlinks
lib/src/mind/semantics/semantic_query.h/.cpp            CAVE-Q subset over the fact base + suggested queries, groupCounts
lib/src/mind/semantics/semantic_rules.h/.cpp            pure L1 rules (v1.2): header grammar, list items, web domains,
                                                        categorize, term documentation (v1.3)
lib/src/mind/semantics/semantic_suggester.h/.cpp        Wingman requests + validation (v1.2): missing values, list items
lib/src/mind/ai/llm/*_wingman                           structured output: system prompt + JSON schema (v1.2)
lib/src/representations/cave/cave_parser.h/.cpp         CAVE subset parser w/ opaque passthrough
lib/src/representations/cave/cave_writer.h/.cpp         deterministic writer
lib/src/representations/cave/cave_outline_representation.h/.cpp
                                                        .cave sidecar load/save, frame <-> O/N mapping (mf/id, mf/name)
```

* `Note` has `id` (Markdown metadata `id:`) and `SemanticFrame semantics`. `Outline` has
  `semantics` + `foreignSemantics`.
* `Memory` owns `CaveOutlineRepresentation` and `Semantics`:
  learn → `caveRepresentation.load(o)`; remember → `semantics.assignIdentities(o)` →
  Markdown save → `caveRepresentation.save(o)`; forget/amnesia → `semantics.invalidate()`.
* `Mind::outlineForget` moves the `.cave` with the `.md` to limbo. Clone, refactor and delete need
  no code: the frames travel with the `Note`/`Outline` objects.
* Configuration: `uiSemanticFactLine` (default off), persisted as
  `* Show attributes in HTML preview: yes|no`. HTML: `HtmlOutlineRepresentation::factsToHtml()`.

### 9.2 Application

```
app/src/qt/semantics/claims_panel.h/.cpp         quick-add + tree (Custom/Incoming/Generated) + buttons + pickers,
                                                 edit and read-only view variants (one class, DRY)
app/src/qt/semantics/claim_item_delegate.h/.cpp  verb/key combo, datatype editors, object completer, confidence spin
app/src/qt/semantics/semantic_edit_tabs.h/.cpp   Description | Attributes | Relationships tabs, labels, commit,
                                                 live template rows, Make Template
app/src/qt/semantics/semantic_query_dialog.h/.cpp  Recall/Recall by Semantics (Ctrl+Shift+Q): query, suggestions, results table,
                                                   Include suggested, Group by
app/src/qt/semantics/ontology_dialog.h/.cpp      View/Ontology: tabs and the only button row (v1.7)
app/src/qt/semantics/ontology_tab.h/.cpp         help + table + details, base class of the tabs
app/src/qt/semantics/ontology_terms_tab.h/.cpp   terms, Define / Customize
app/src/qt/semantics/ontology_notebook_tab.h/.cpp  the Ontology Notebook and its repair
app/src/qt/semantics/ontology_references_tab.h/.cpp  decisions about references (§21)
app/src/qt/semantics/ontology_suggestions_tab.h/.cpp  review of suggestions (v1.2)
app/src/qt/semantics/term_look.h/.cpp            the look of terms and things from the Ontology - one place (v1.3)
```

Changed: `note_edit_view`, `outline_header_edit_view` (tabs); `note_edit_presenter`,
`outline_header_edit_presenter` (load + commit); `outline_view_splitter` (bottom tabs);
`outline_view_presenter` (refresh + navigation); `note_view_presenter`,
`outline_header_view_presenter` (refresh); `assoc_leaderboard_presenter`, `main_window_presenter`
(bottom panel visibility); `configuration_dialog` (fact line checkbox); `model_meta_definitions`.

### 9.3 Tests

`lib/test/src/semantics/cave_test.cpp` (25 tests): IDs, parser (single line, blocks, continuations, comments,
opaque content, quick-add), writer (quoting, round trip), Markdown `id:`, commit/persistence/reload/rename,
fallback mapping + foreign frames, generated + incoming claims + dangling, clone/refactor/forget,
sidecar path, HTML fact line; v1.1 query, compare, templates; v1.2 rules, suggestions, anchors, link facts,
list items, suggester; v1.3 Ontology look and documentation, definition fact line. The app is verified by an
offscreen Qt harness (screenshots of the panels and dialogs) - not committed.

## 10. Plan (iterations)

Status: phases 0-6 done, except the **CAVE ID rename** of phase 6 (backlog P-1); phase 7 was replaced by
Copy as CAVE + multi-line paste (I33); "later" items are in the [backlog](README.md#pending-work-planned).

| Phase | Deliverable | Done when |
| --- | --- | --- |
| **0. Design** | this document, iterated with the author | open questions answered, v1.0 approved |
| **1. Model & .cave R/W** | `semantics/` lib: claim, frame, document, parser, writer, IDs, `SimpleSemanticStore`; unit tests | round-trip tests green; `.cave` loads and saves with its O |
| **2. Edit tabs (custom)** | the Description/Attributes/Relationships tabs in the N and O editors; quick-add, delegates, save/cancel | custom attributes and relationships of O/N are edited and persisted |
| **3. Vocabulary & open world** | builtin vocabulary, the ontology Notebook, auto-creation of unknown verbs/keys/classes, colors, inverses | a new verb typed in the editor appears in Ontology/Verbs with a color |
| **4. Generated & incoming claims** | the generator, read-only groups, inverse display | generated/incoming rows are shown correctly for O and N |
| **5. View mode** | the bottom-pane tabs, navigation, optional HTML fact line | attributes/relationships visible and navigable in view mode |
| **6. Lifecycle & robustness** | N move/refactor/delete, O forget/clone, orphan frames, dangling references, CAVE ID rename | no semantic data lost or orphaned in the standard O/N operations |
| 7. (optional) CAVE source mode | raw CAVE editing of a frame with highlighting | round trip without loss |
| later | **production backend** | append-only, compaction, index, queries, CLI/MCP interop, embeddings |

---

## 11. Open questions

The design questions of v1.0 are resolved (D5–D9 in [§13](#13-decision-log)). Open questions, pending work and the
vision of later versions are consolidated in the [backlog](README.md#backlog-open-questions-pending-work-vision).

## 12. Departures from CAVE

| CAVE | MindForger | Why |
| --- | --- | --- |
| append-only store, retraction `@ 0%` | v1 rewrites the whole `.cave` on save | simplified BE; Git keeps the history; production BE may return to append-only |
| no verb hierarchy | `EXTENDS` on the verb definition Ns (`subproperty-of`) - designed, unused so far (I27) | research §"verb taxonomy"; for future inference |
| verb metadata is ordinary claims | ontology **Notebook** Ns hold the verb/key/class definitions | dogfooding: definitions are browsable, documented knowledge |
| generated facts would be claims | generated claims are computed, not stored | avoids duplicating `.md` and diff noise |
| up to 3 ID segments are recommended (`domain/entity/aspect`), there is no maximum | not limited either; IDs made by MindForger have 2 segments, `o/n`. A first segment which is a Notebook or `cls`, `mf`, `mf-type` has a meaning ([SM_KNOWN_ISSUES.md](SM_KNOWN_ISSUES.md) K2, K3) | the whole name is the identity, as in CAVE |
| claims are written by people or tools | rule output (anchors, header grammar, list items, links) is derived, never stored | v1.2, D14: never stale |
| verbs and keys are plain names | the Ontology adds labels, colors, icons, descriptions (display only) | v1.3, D22, D23 |

---

## 13. Decision log

| # | Date | Decision | Notes |
| --- | --- | --- | --- |
| D0 | 2026-12-21 | CAVE is inspiration, not dogma | departures listed in §12; the CAVE book is kept in `cave/` as a reference |
| D1 | 2026-12-21 | N identity = `id: <crockford32>` in the `.md` section metadata | §4.2 option A |
| D2 | 2026-12-21 | Short CAVE IDs: `ml`, `ml/rmse`, Crockford suffix only on collision | §4.1 |
| D3 | 2026-12-21 | View mode: Associations · Attributes · Relationships tabs in the bottom-left pane (+ optional HTML fact line, off by default) | §8 |
| D4 | 2026-12-21 | One "Ontology" Notebook with Verbs / Classes / Attributes sections | §5.1 |
| D5 | 2026-12-21 | Generated claims are never persisted in v1 (export on demand is later) | default = recommendation |
| D6 | 2026-12-21 | Tags stay in `.md`; shown as generated `HAS tag:` claims | default = recommendation |
| D7 | 2026-12-21 | Editor tabs at the bottom (`South`), close to the buttons | default = mockup |
| D8 | 2026-12-21 | The parent-child combo (Composition/Aggregation/Is-a) stays as is in v1 | out of scope, revisit later |
| D9 | 2026-12-21 | N `id:` is written only to Ns that have a custom semantic frame | minimal `.md` churn |
| D10 | 2026-12-21 | v1.1: CAVE-Q subset over custom + generated facts, non-modal dialog w/ results table | §15.2 |
| D11 | 2026-12-21 | v1.1: templates = CAVE `EXPECTS` on class definitions, shown as fill-in rows | §15.3 |
| D12 | 2026-12-21 | v1.1: health = generated `mf/missing` attribute (a query, no extra UI) | §15.3 |
| D13 | 2026-12-21 | v1.1: backlinks and class instances are incoming rows | §15.4 |
| D14 | 2026-12-21 | v1.2: rule output (anchors, header grammar, list items, link facts) is derived on the fly, never persisted | §16 - only human decisions are stored |
| D15 | 2026-12-21 | v1.2: machine claims are `#suggested` (CAVE convention), not facts until accepted; rejection = negation | §16 |
| D16 | 2026-12-21 | v1.2: Wingman suggests only closed sets (enums, categories) w/ structured output and Ontology descriptions | measured on a CPU, §16 |
| D17 | 2026-12-21 | v1.2: no confidence and no auto-accept until calibrated | §16 |
| D18 | 2026-12-21 | v1.2: local Ollama recommended; cloud providers optional, confirmed before Note text is sent | privacy first |
| D19 | 2026-12-21 | v1.2: `EXCLUDES` applies to the named N only; Shortcut Ns (`X >>>`) are not anchored | found on real data |
| D20 | 2026-12-21 | v1.2: no embeddings and no decision models (`/v1/systemone`) in the product for now | measured, §16 |
| D21 | 2026-12-22 | "semantic memory" instead of "semantic layer": facts and concepts distilled from Notes (episodes) | naming |
| D22 | 2026-12-22 | v1.3: every term has label, color, icon, example and a description = first paragraph of its definition N text | §17 |
| D23 | 2026-12-22 | v1.3: labels are display only - claims, files and queries keep names | §17 |
| D24 | 2026-12-22 | v1.3: verb `subject-class`/`object-class` warn and filter completion, they never block (open world) | §17 |
| D25 | 2026-12-22 | UI terminology: relationship / attribute / to instead of verb / key / object; Ontology section *Relationships* | [glossary](SM_GLOSSARY.md) |
| D26 | 2026-12-22 | Menus: *Mind* has Adapt · Ontology · Review Suggestions · Scope in one section; *Recall* starts w/ Full-text Search, *Recall by Embeddings* (`MF_WIP` reminder) and *Recall by Semantics* (`Ctrl+Shift+Q`), then the Recall ... by ... items and Find on Web (no separator); the normal UI wording is *Knowledge*, *Find*, *Find by Semantics* (`mindforger_en.ts`) | author's call |
| D27 | 2026-12-22 | **Standard hardware: NVIDIA RTX 4070 12 GB** - a CPU-only laptop is the weakest case for prototyping; designs do not compromise for small CPU models | author's call; [SM_LOCAL_MODELS.md](SM_LOCAL_MODELS.md) |
| D28 | 2026-12-22 | v1.4 Ask: Wingman only **writes** queries; MindForger validates, runs and counts; failed queries go back once w/ their errors | §18 |
| D29 | 2026-12-22 | v1.5: a class reference is always explicit - `cls/<name>`; the object of `IS`, `EXTENDS` and `EXTENDED-BY` is always a class, never a Notebook, Note or free entity | §19.2 |
| D30 | 2026-12-22 | v1.5: **no silent guessing** - the UI shows the kind and the ID of every thing; an ambiguous or unresolvable reference is asked or reported, never re-attached | §19.1, author's call: integrity over brevity |
| D31 | 2026-12-22 | v1.5: icons are never the only explanation - a visible legend next to every list of things and tooltips in words | §19.3, author's call |
| D32 | 2026-12-22 | Notebooks, Notes and free entities get no prefix (`nb/`, `ent/`) - the UI shows the kind and `.cave` stays readable | §19.2 |
| D33 | 2026-12-22 | v1.6: exactly one Ontology Notebook, identified by tag `mindforger-ontology`; default file `mindforger-ontology.md`, any name works; no lookup by file name, no backward compatibility | §20.1, author's call |
| D34 | 2026-12-22 | v1.6: more Ontology Notebooks, or a deleted one > MindForger does not choose and defines no new terms until the user decides; claims are saved | §20.2 |
| D35 | 2026-12-22 | v1.6: *Check & Repair* only adds Notes, never changes, moves or deletes them; standard terms are not copied to the Notebook - *Customize* does it one by one | §20.3, author's call |
| D36 | 2026-12-22 | v1.7: claims are attached only if it is **certain** which Notebook or Note they belong to, everything else is kept unchanged and waits for the decision of the user | §21, author's call |
| D37 | 2026-12-22 | v1.7: an ID which is used by any claim is never given to a new Notebook or Note silently | §21.2 |
| D38 | 2026-12-22 | v1.7: one dialog w/ tabs (*Ontology*) instead of more dialogs and menu items | §22, author's call |
| D39 | 2026-12-22 | v1.7: *Ontology* is in the *View* menu below *Knowledge Graph Navigator* (`G`, Ctrl+Shift+G; *Tags* have Ctrl+Shift+T), *Notebook > Make Ontology* is below *Make Home*; supersedes the *Mind* menu of D26 | §22, author's call |
| D40 | 2026-12-22 | Every Wingman request can be stopped; Ask keeps running when its dialog is closed, everything else is modal; no timeout of requests as a slow local LLM is not a failure | §18.6, author's request |
| D41 | 2026-12-22 | *Find Uses* in *Ontology > Terms* opens the query of the term; an empty result names the unknown term | §22, author's request |
| D42 | 2026-12-22 | Completion is given by the position in a claim or query only, nothing is written until the user picks it; upper case is made only for finished `HAS`, `NOT` and known relationships; new terms are announced in the row | §23, author's request |
| D43 | 2026-12-23 | Tabs are Relationships first, Attributes second (view and editor) as the semantic memory is relationship centric; supersedes the order of D3 | author's call |
| D44 | 2026-12-23 | *Mind > Semantics* (*Knowledge > Semantics* in the normal UI) shows/hides both tabs in the view and editor; it is a UI setting only - claims are kept, unsaved ones are saved by *Remember* | author's request |
| D45 | 2026-12-23 | *Copy Value* in the context menu of attributes; *Ontology* button in the main toolbar | author's request |
| D46 | 2026-12-23 | Deletion of a Note (w/ its children) of the Ontology Notebook which defines used terms shows a warning w/ the terms and the number of things which use them, *No* is the default; it is not forbidden. Parent classes, templates (`EXPECTS`) and reverse relationships are uses too | author's request |
| D47 | 2026-12-23 | No *Advanced* tab in the *Edit Note* and *Edit Notebook* dialogs - it duplicated generated attributes | author's request |
| D48 | 2026-12-23 | *Recall by Semantics* has a *Help* tab: how to ask and query, examples, what is sent to Wingman and the meaning of icons; the legend is not repeated in its *Ask* and *Query* tabs (tooltips stay) - narrows D31 | author's request |
| D49 | 2026-12-23 | `Ctrl+Shift+J` shows the next tab in the view and in the editor, it is in the tooltip of every tab; `Ctrl+PgUp/PgDn` still work in the editor. It is a shortcut of the main window, not a menu action, as the *View* menu is disabled in the editor | author's request |
| D50 | 2026-12-23 | **Shortcut Note** `X >>>`: X is described elsewhere. Target = `SHORTCUT-TO` claim (ID, survives renames), else the first link to a Notebook / Note, else a Note of the same name (`extract: headers`). `SHORTCUT-TO` / `SHORTCUT-FROM` and `IS mf/shortcut-note` are derived; `ALIAS` only if the target has the same name; `^^^` is left as it was. Hidden in Note pickers unless *include >>>* is checked | author's call; in real data most shortcuts link to a target with another name |
| D51 | 2026-12-23 | Ask sends all generated classes, attributes and relationships w/ descriptions, before the terms of the user; `num_ctx` is requested when the prompt does not fit the default context of Ollama (4096) | "Notes w/ broken links?" was answered by `mf/missing`: Wingman did not know `mf/broken-link` |
| D52 | 2026-12-23 | Queries: `,` is AND (as in CAVE-Q). `NOT` is a MindForger extension - CAVE-Q has no negation as failure. CAVE-Q has OR for relationships only (`(A\|B)`), it is not implemented | CAVE book §9.4, §9.5 |
| D53 | 2026-12-23 | Shortcut Note is created by the *New Note* dialog (check box = `>>>` suffix, target), not by a menu item. `mf/shortcut-note` is not `mf-type/shortcut`: `mf-type/*` mirrors the *Type* chosen by the user (exactly one per Note), a shortcut is found by its name | author's call |
| D54 | 2026-12-23 | `mf/path` of a Note is its locator: file path + `#section`; no *Advanced* tab in the *New Note* and *New Notebook* dialogs, the path is in the tooltip of the name | author's request |
| D55 | 2026-12-23 | Rename of a class definition (`class:` or the Note name if they were the same) offers to rename the class in all claims; `IS mf/class`, `mf/attribute`, `mf/verb` can be claimed, the key of the term is filled in from the Note name | an orphaned `MAPE IS metrics` had to be fixed by hand |
| D56 | 2026-12-23 | The index is rebuilt once per save, parsed links of a text are reused until the text is changed (hash) | save was 2 rebuilds, 3/4 of each was parsing of links of unchanged Notes |
| D57 | 2026-12-24 | **Map** tab (UML like diagram) in the view (after *Associations*): `QGraphicsView` w/ a fixed layout, not HTML and not the force-directed graph of the Navigator, so that things are always at the same place. Facts only; claims w/ generated terms are collapsed; at most 5 things per relationship until asked for more; missing attributes (`EXPECTS`) are dimmed; an incoming relationship is shown as it was claimed (`USES`, not `USED-BY`). lib: `SemanticDiagram`, app: `SemanticDiagramView` | reading lists of relationships and attributes is slow; a second web view is heavy |
| D58 | 2026-12-24 | **Relationship** is one connection (`RMSE USES core`), **relationship type** is its kind (`USES`) - in the Ontology dialog, notices of new terms, the column of the *Relationships* tab and errors of queries. *Relationships* section of the Ontology Notebook and `mf/verb` are data, they are not renamed - narrows D25 | one word for both was confusing (glossary T3) |
| D59 | 2026-12-25 | *Pointer Note* is renamed to **Shortcut Note** everywhere - UI, documentation, code and generated terms: `SHORTCUT-TO` / `SHORTCUT-FROM` (was `POINTS-TO` / `POINTED-FROM`), `mf/shortcut-note`, `mf/broken-shortcut`. The suffix `>>>` is kept; no migration, as the old names were never released | author's call: a pointer is a term of programmers, one term everywhere |
| D60 | 2026-12-25 | **Taxonomy** = a tree of nested Notes in the Ontology, its root says `IS mf/taxonomy`. The position gives `IS mf/class`, `class:` and `EXTENDS`, derived and never stored. Super classes up to the root are shown as generated rows for `IS` and `ABOUT` a class; they are not facts, queries follow the tree. `ABOUT` / `SUBJECT-OF` is a standard relationship type. A class as the target of any relationship (but `EXTENDS`) stands for its sub classes too. Details: [SM_TAXONOMIES.md](SM_TAXONOMIES.md) | the outline is the best tree editor we have; stored definitions would be wrong after each move; facts would count things several times |
| D61 | 2026-12-25 | *View > Ontology* has a *Help* tab: tabs of the dialog, how to create, use and change a taxonomy, meaning of icons of terms and things. All three helps are rendered by `TermLook::helpHtml()` | author's call: nobody can guess that nested Notes and one claim make a taxonomy |
| D62 | 2026-12-25 | A new class with `/` in its name is questioned: `bike/tire` > *did you mean tire?* - in the row, *Pick Class...* and the Ontology check (`Semantics::findSimilar()`). It is a question, the name can be used | `/` is not a hierarchy, SM_KNOWN_ISSUES.md K4 |
| D63 | 2026-12-25 | The Ontology Notebook has the section *Taxonomies* next to *Relationships*, *Classes* and *Attributes*; its text says how to add one. A missing section is reported and added by *Repair*. The section is for order only: a taxonomy is marked by `IS mf/taxonomy`, wherever it is in the Ontology | author missed it there; a visible place is the best hint |
| D64 | 2026-12-26 | Button *New Taxonomy...* in the *Ontology Notebook* tab asks for a name and adds the root Note w/ `IS mf/taxonomy` to *Taxonomies* (`Semantics::defineTaxonomy()`). A name of a defined class is refused | four manual steps, of which *Demote* is easy to miss |
| D65 | 2026-12-26 | The Notebook or Note says its own ID: a line above claims in *Relationships* and *Attributes* (view and edit) w/ *Copy ID*, and below the name in the *Map*. If it defines a class, `cls/...` is first and is copied (`Semantics::getClaimId()`), the ID of the Note follows as *defined by* | rows show only the relationship type and the target, the subject was not visible anywhere (D30) |
| D43 | 2026-12-22 | Save defines only terms which nobody has used yet; a term which is used, but not defined, is never defined silently, as its definition might only be missing | §23, author's request |

---

## 14. Implementation checklist

Legend: `[x]` done, `[ ]` to do. Keep this up to date so the work can resume after an interruption.

### Phase 1: Model & .cave R/W (lib)

- [x] `CaveClaim` — claim model (`semantic_frame.h`) + CAVE line rendering (`CaveWriter::toLine`)
- [x] `CaveId` — slugify, Crockford Base32, unique ID
- [x] `CaveParser` — single line, `HAS` prefix block, continuation, comments, opaque passthrough
- [x] `CaveWriter` — deterministic writer
- [x] `SemanticFrame` (per O/N) + foreign frames (per O)
- [x] semantic store seam = `CaveOutlineRepresentation` (sidecar path, load, save, mapping) + `Semantics` (index, incoming)
- [x] N `id:` in the Markdown section metadata (parse + write, last property)
- [x] `Memory` integration (load with O, save with O)
- [x] unit tests (parser, writer round trip, IDs, store, metadata id)

### Phase 2: Edit tabs (app)

- [x] claims model (`QStandardItemModel` in `ClaimsPanel`, Custom/Incoming/Generated groups, RW/RO)
- [x] attributes panel (quick-add, tree, buttons, delegates)
- [x] relationships panel (quick-add w/ verb+entity completion, tree, buttons, pickers, delegates)
- [x] Tabs in `NoteEditView` + `OutlineHeaderEditView` (South, counts, dirty marker, Ctrl+PgUp/PgDn)
- [x] Presenters: load frame into panels, save with Remember, discard with Cancel

### Phase 3: Vocabulary & open world

- [x] `SemanticVocabulary` builtin verbs (CAVE std + inverses, MF generated), attribute keys
- [x] Ontology Notebook load (verbs/classes/attributes from its frames)
- [x] Auto-create unknown verbs/keys/classes in the Ontology Notebook on save
- [x] Verb colors, inverse, datatype-driven value editors

### Phase 4: Generated & incoming claims

- [x] generator of generated claims (`Semantics::getSystemRows`: class, type, structure, tags, links, metadata)
- [x] Incoming claims via inverse verb
- [x] Read-only Generated/Incoming groups in panels

### Phase 5: View mode

- [x] Associations · Attributes · Relationships tabs in `OutlineViewSplitter`
- [x] Refresh on O/N view, counts in tabs, generated group (unfolded)
- [x] Navigation on double-click / Enter
- [x] Optional HTML fact line (config, default off)

### Phase 6: Lifecycle & robustness

- [x] N delete → drop frame
- [x] N refactor/move to another O → move frame
- [x] O forget → `.cave` follows `.md` to limbo
- [x] O clone → copy frames
- [x] Dangling references shown as ⚠
- [x] Orphan frames kept (opaque) and never lost
- [ ] CAVE ID rename across `.cave` files (backlog P-1)

### Phase 7: Final

- [x] all lib unit tests green (208/208)
- [x] app builds
- [x] cross-check vs. the plan, summary table

### Phase 8: v1.1 - query, templates, backlinks (§15)

- [x] fact base: custom facts (cheap, taxonomy + templates) and generated facts (lazy, queries only)
- [x] CAVE-Q subset: `IS` w/ sub classes, reverse verbs, `+`/`*` hops, `HAS` value/compare, filters, `NOT`, joins
- [x] value comparison: numbers w/ units (no conversion), ISO dates w/ precision, text, `~` contains
- [x] Semantic Query dialog (now *Recall by Semantics*, D26): suggestions from the repository, results table w/ attribute columns, copy as Markdown
- [x] click-to-query: double click / Find Similar on attributes, classes and free entities
- [x] class templates: `class EXPECTS term`, inherited via `EXTENDS`, fill-in rows, Make Template, `mf/missing`
- [x] class definitions list their instances (`HAS-INSTANCE`, incoming)
- [x] backlinks (`LINKED-FROM`, incoming)
- [x] quick-add: other kind of claim goes to the other tab, fills its template row, multi-line CAVE paste
- [x] builtin verbs w/ reverses: `REPLACES`, `DEPRECATES`, `OWNS`, `MENTIONS`, `EXPECTS`
- [x] tests: lib 210/210 (query, compare, templates, health, instances, backlinks), UI harness (editor, view, query, paste)

### Phase 9: v1.2 - extraction rules, suggestions, review (§16)

- [x] suggestion lifecycle: `#suggested` not a fact (queries, templates, incoming), accept, reject = negation, any source
- [x] link classifier: `mf/domain`, `mf/attachment`, `mf/broken-link`; memory-root relative links; percent-decoded paths
- [x] header grammar (`extract: headers`): abbreviation + acronym validator, expansion, aliases, `X >>>` -> `ALIAS`
- [x] anchors: `children-are` (nearest wins), `children-claim` (quick-add syntax), `EXCLUDES`; Note > Semantics > Classify Children As...
- [x] list items (`extract: list-items`, `item-class`): checkbox entities, status, domains, keyword categories, anchors
- [x] aliases in query constants, `groupCounts` + Group by, Include suggested
- [x] Wingman: system prompt + JSON schema structured output (Ollama, OpenAI, OpenRouter)
- [x] Suggest Missing Values (enum attributes), Classify List Items, Review Suggestions, claims panel Accept/Reject
- [x] tests: lib 217/217 (23 CAVE tests), offscreen UI harness, benchmarks on a 24.5k Note repository and a CPU

### Phase 10: v1.3 - Ontology as documentation (§17)

- [x] one `SemanticTerm` (label, color, icon, example, description) for verbs, attributes and classes
- [x] definition N text = documentation: first paragraph, `- value: description` lines, author hints in HTML comments
- [x] verbs: `reverse-label`, `subject-class`, `object-class`, `transitive` (queries follow chains), `symmetric`
- [x] datatypes `color`, `emoji`, `class` w/ editors (palette, emoji list, class combo)
- [x] builtin verbs and attributes ship descriptions
- [x] look everywhere: claims panel, editors, completers, query (headers, cells), review, Ontology overview
- [x] generated definitions: hint for the author + the first use as `example`
- [x] View > Ontology: all terms, descriptions, uses, origin; without description / unused filters
- [x] definition Ns always show their fact line (colors as swatches)
- [x] tests: lib 219/219 (25 CAVE tests)


### Phase 11: v1.4 - Ask (§18)

- [x] *Recall by Semantics* w/ *Ask* and *Query* tabs; click-to-query opens the Query tab
- [x] request: syntax w/ placeholders, used terms w/ labels and descriptions, Notebooks and frequent targets (IDs), question > query examples from the user's data; no Note text
- [x] validation: CAVE-Q parser + unknown classes, relationships and attributes; placeholder brackets unwrapped; one retry w/ the errors
- [x] constants may be exact names of Notebooks and Notes (`?x USES "MAE"`)
- [x] Semantic Search stub removed, *Recall by Embeddings* reminder (`MF_WIP`)
- [x] normal UI wording (*Find by Semantics*, *Knowledge*) in `mindforger_en.ts`; l10n catalogs re-indexed
- [x] tests: lib 221/221 (28 CAVE tests); measured end-to-end w/ `qwen3.5:2b` on a CPU

### v1.5: Integrity of references (§19)

- [x] step 1: `cls/` in files, facts, queries and the UI; files w/o the prefix are read and rewritten on save
- [x] step 1: kind and ID of every thing, visible legend, tooltips in words
- [x] step 1: query result knows which columns are things and which are attribute values
- [x] step 2: safe loading - Ns w/ the same name, copied files, IDs which are still referenced (v1.7, §21)
- [ ] step 3: "which one did you mean?" list and the "new free entity" notice (backlog P-17)

### v1.6: Ontology management (§20)

- [x] exactly one Ontology Notebook: tag `mindforger-ontology` + generated `IS mf/ontology`, any file name
- [x] states: missing, deleted (in limbo), ready, more than one; new terms are defined only if it is clear where
- [x] Ontology... dialog: Open, Create, Restore, Change / Choose, Check & Repair, Define / Customize a term
- [x] warnings: claim editors, start of MindForger (more Notebooks), delete of the Ontology Notebook
- [x] legacy *Verbs* section and lookup by `ontology.md` removed

### v1.7: Safe references, one dialog (§21, §22)

- [x] a claim is attached only if it is certain which Notebook or Note it belongs to
- [x] shared IDs, detached claims, IDs of missing Notes, new things w/ an old name, `.cave` w/o `.md`: reported, the user decides
- [x] warnings: claim panels, start of MindForger
- [x] Ontology dialog w/ tabs Terms, Ontology Notebook, References, Suggestions; *Review Suggestions...* menu item removed
- [x] tests: lib 244/244 (49 CAVE tests)

---

## 15. v1.1: Semantic query, class templates, backlinks

v1.0 made it possible to *write down* attributes and relationships. v1.1 makes them *useful*: they can
be asked, they guide what to write, and they connect Notes which were connected only implicitly.

### 15.1 Use cases (new in MindForger)

| Use case | How |
| --- | --- |
| "Which laptops have at least 32 GB RAM and who owns them?" | `?x IS laptop, ?x HAS ram >= 32 GB, ?x OWNED-BY ?owner` |
| "Show all my laptops as a table" (a database view of a class) | `?x IS laptop` - columns are the attributes of the found things |
| "What did this one replace - transitively?" | `?new REPLACES+ macbook-pro-2014` |
| "Everything Alice owns / is mentioned in" | double click `person/alice` in Relationships |
| "Things with the same value" (`status: retired`, `tag: ai`) | double click the attribute, or right click > Find Similar |
| "Every laptop should have cpu, ram, price" | Make Template on a laptop > other laptops get fill-in rows |
| "Which Notes are incomplete?" | `?x HAS mf/missing: ?what` (suggested first when anything is missing) |
| "What are the instances of this class?" | open the class in the Ontology > Relationships > Incoming |
| "Who links to this Note?" | Incoming > `LINKED-FROM` (backlinks) |
| "Notes w/o description", "modified this week" | suggested queries over generated facts |
| "Put the result into a Note" | Copy as Markdown |
| "Move claims around / take them from an LLM" | Copy as CAVE, then paste more lines of CAVE into the quick-add line |

### 15.2 Query language (CAVE-Q subset)

Premises are joined by `,` (AND). Terms: `?variable`, `_` wildcard, constant (CAVE ID, class, entity, value).

```cave
?x IS cls/regression-metric       ; instance of the class or of its sub classes (X EXTENDS+ class), cls/ is optional
?x USES core                      ; relationship; reverse verbs work too: core USED-BY ?x
?x USES+ core                     ; one or more hops (* zero or more)
?x HAS price                      ; attribute exists
?x HAS price: ?p                  ; value binding
?x HAS direction: lower-is-better ; value (case insensitive)
?x HAS price < 1000               ; comparison: = != < <= > >= ~ (contains)
?p >= 10 CZK                      ; filter on a bound variable
NOT ?x HAS price                  ; negation as failure
```

* A verb defined `transitive: true` in the Ontology follows its chains without `+` (v1.3, §17); constants may be
  names or aliases of things (v1.2); suggestions are facts only w/ *Include suggested*.

* Facts = custom claims + **generated claims** (`IN`, `CHILD-OF`, `LINKS-TO`, `tag`, `mf/modified`, ...) +
  `mf/missing`. So queries mix what the user wrote with what MindForger knows.
* Values: numbers w/ units compare numerically, units must match (no conversion, CAVE book §5.2);
  ISO dates compare w/ the precision of the operand (`2026-12` matches the whole month); otherwise text.
* Departures from CAVE-Q: `NOT` is added, no `WHERE`/`ORDER BY`/`OPTIONAL`/verb alternation (YAGNI - the table sorts,
  filters are premises), inline comparison `?x HAS price < 1000` is a MindForger shorthand.

### 15.3 Class templates: `EXPECTS`

CAVE `type EXPECTS attribute|VERB` (book chapter 13) declares what instances of a class should have.
MindForger turns it into templates:

```cave
ontology/laptop IS mf/class
ontology/laptop HAS class: laptop
ontology/laptop EXPECTS cpu        ; lowercase = attribute
ontology/laptop EXPECTS OWNED-BY   ; UPPERCASE = relationship
```

* Expectations are inherited through `EXTENDS` (sub class gets all super class expectations).
* Editor: once a Note says `IS cls/laptop` (even before it is saved), the Attributes/Relationships tabs show
  **fill-in rows** (dimmed key, hint with values/unit/datatype). Typing the value makes it a claim, empty
  rows are not saved. The tab label tells `Attributes (1/11, 2 missing)`.
* Make Template (Attributes tab): turns the attributes (and chosen relationships) of the edited Note into
  `EXPECTS` claims of its class definition in the Ontology - templates are defined by example.
* View: missing values are shown as `missing` rows; `mf/missing` is a generated attribute, so the health
  check is the query `?x HAS mf/missing: ?what`.
* An expectation is satisfied by a custom claim, a generated claim (`EXPECTS tag`) or a reverse claim of
  another thing (`EXPECTS OWNED-BY` by `person/x OWNS this`).

### 15.4 Backlinks and instances

* `LINKED-FROM` incoming rows: Notebooks and Notes whose description links here (`LINKS-TO` reversed).
* `HAS-INSTANCE` incoming rows of a class definition: things which are the class or its sub classes.

### 15.5 Backend (good enough)

* Two-level fact base: **custom facts** (user claims + class definition projections; cheap) serve the
  taxonomy, templates and health of the viewed thing; **generated facts** of all O/Ns are built lazily
  only when a query runs. Measured on a repository w/ 640 Notebooks / 24,535 Notes:
  index 140 ms, view refresh after save ~200 ms (then 0 ms), all facts (319k) ~600 ms on the first
  query after a save, then queries in 5-120 ms (v1.1; v1.2 numbers in §16.3).
* The production backend should index incrementally (see I30).

---

## 16. v1.2: Extraction rules, suggestions, review

v1.1 made semantics queryable; v1.2 makes them cheap to get. The methodology, case studies and CPU measurements
are in [SM_ONTO_MODELING.md](SM_ONTO_MODELING.md) (case studies anonymized); this section is the summary.

### 16.1 Principles

* **Persist decisions, not outputs** (D14): the user writes rules once - an anchor on a parent Note, keywords on a
  class, an opt-in on a Notebook - and MindForger derives the facts on the fly, like generated facts. They are never
  stale and never churn the `.cave`.
* **Machine claims are suggestions** (D15): `ml/mae HAS direction: lower-is-better @src:qwen3.5-2b #suggested` is not
  a fact until accepted; Reject writes `HAS NOT ...`, which blocks the same suggestion from any model.
* **Small local models pick, they don't write** (D16): on a CPU-only laptop a 2B model completed an enum attribute
  of English Notes right in 80 % of cases (12-15 s per Note) when the Ontology described the values, 40 % when it
  didn't; categorizing terse personal list items stayed ≤ 33 %. Hence closed sets, descriptions in the prompt,
  human review (D17).

### 16.2 Vocabulary (builtin)

| Term | Where | Meaning |
| --- | --- | --- |
| `extract: headers \| list-items` | Notebook | opt-in of the header grammar / checkbox list items |
| `item-class: <class>` | Notebook | class of its list items (default `item`) |
| `children-are: <class>` | Note | its descendants (and list items) are instances of the class; nearest wins |
| `children-claim: "VERB object"` / `"key: value"` | Note | claim added to the descendants; accumulates |
| `EXCLUDES <note>` / `EXCLUDED-BY` | Note | the named descendant is not anchored |
| `keywords: "a, b"` | class definition | dictionary for categorizing list items |
| `alias`, `expansion`, `abbreviation`, `name`, `status` | any | header grammar, list items, entity resolution |
| `mf/domain`, `mf/attachment`, `mf/broken-link` | generated | link classifier |

### 16.3 Code

`semantic_rules` (pure L1 rules), `semantic_suggester` (Wingman requests + validation), `Semantics` (derived facts,
caches per index refresh, suggestions, aliases), `semantic_query` (alias-aware constants, `groupCounts`),
`review_suggestions_dialog`, claims panel and query dialog extensions. Performance on 24.5k Notes: index 240 ms,
all facts ~0.8 s (lazy, first query after a save), Note views 0.1-2.6 ms.


### 16.4 Anchors are first-class (found by writing `SM_USER_DOC.md`)

Walking the user guide on real data showed that anchor-derived claims had to count like the user's own claims:

* `children-are: <new class>` defines the class in the Ontology, like `IS <new class>` does.
* Anchor claims are **custom facts** (cheap level), so a class definition lists anchored instances (`HAS-INSTANCE`).
* Anchor relationships are **incoming rows** of their object: *Regression problems* lists the 14 anchored metrics and
  losses as `EMPLOYS`.
* The editor's fill-in rows include the templates of anchor classes, minus what the anchors already give.

User guide: [SM_USER_DOC.md](SM_USER_DOC.md) (step by step on the ML Notebook).

### 16.5 Suggestions for a whole Notebook

*Notebook > Wingman LLM > Suggest Missing Values* asks for every incomplete N of the Notebook (window-modal progress
with *Stop*, suggestions made before a stop or failure are kept), then opens *View > Ontology > Suggestions*. A key with a
suggestion waiting for review is not asked again, so re-running is cheap.

---

## 17. v1.3: Ontology as documentation

The Ontology is the vocabulary of the semantic memory and its documentation in one place. Every term (verb,
attribute key, class) is a definition N: its **text** says what the term means, its **claims** give the look and
the semantics. The look is shown wherever the term appears; files, claims and queries keep the names (D23).

### 17.1 Definition keys

| Key | Verb | Attribute | Class | Meaning |
| --- | --- | --- | --- | --- |
| `label` | ✓ | ✓ | ✓ | display name (`used for`, `better when`, `loss function`) |
| `color` | ✓ | ✓ | ✓ | `"#rrggbb"` (quoted - `#` starts a CAVE tag) - verbs default to a palette color |
| `icon` | ✓ | ✓ | ✓ | emoji - a class icon marks its instances (📉 MSELoss) |
| `example` | ✓ | ✓ | ✓ | CAVE claim - generated from the first use |
| `reverse`, `reverse-label` | ✓ | | | reverse verb and its display name (`EMPLOYS`, `employs`) |
| `subject-class`, `object-class` | ✓ | | | domain and range: misfits are warnings, completion offers fitting objects (D24) |
| `transitive` | ✓ | | | `?x VERB y` follows chains (as `VERB+`) |
| `symmetric` | ✓ | | | the verb is its own reverse |
| `datatype`, `values`, `unit`, `multiple` | | ✓ | | value editor and validation |
| `extends`, `keywords`, `EXPECTS` | | | ✓ | hierarchy, list item dictionary, template |

### 17.2 Text of a definition N

* The **first paragraph** is the description: tooltips, completers, the Ontology overview and Wingman prompts.
* `- value: description` lines describe enum values (tooltips of values, Wingman picks them right more often).
* HTML comments are hints for the author: a generated definition starts with one (invisible in the view).
* Builtin and generated terms ship descriptions, a definition w/o description keeps the builtin one.

### 17.3 UI

* Claims panel: view mode shows labels and icons, edit mode keeps names; color chips; rich tooltips; objects
  w/ the icons of their kind and class and w/ their ID (§19.3); warning when the subject/object does not fit the verb.
* Editors: color (palette), emoji, class (combo of classes), enum values w/ descriptions.
* Recall by Semantics: suggested queries and attribute columns by display names, things w/ class icons.
* Suggestions tab: `better when: higher-is-better`.
* View > Ontology: all terms w/ label, description, uses and origin; *without description* and *unused* show
  what to polish. Definition Ns show all their attributes under the title.

### 17.4 Code

`SemanticTerm` (+ `VerbTerm`, `AttributeTerm`, `ClassTerm`) in `semantic_vocabulary`, `SemanticRules::termDocumentation`,
`Semantics::getClassesOf`/`getUses`, transitive verbs in `semantic_query`; app: `TermLook` (one place for the look),
`OntologyDialog`.

---

## 18. v1.4: Ask - questions in natural language

*Recall by Semantics* (normal wording *Find by Semantics*, `Ctrl+Shift+Q`) has three tabs: **Ask** for a question in
natural language, **Query** for CAVE-Q and **Help**. Ask is what most people use; Query is where an answer is checked, refined,
grouped and copied.

```
┌ Find by Semantics ────────────────────────────────────────────────┐
│ ╭ Ask ╮╭ Query ╮╭ Help ╮                                           │
│ You: Which metrics should I minimize for regression?              │
│ Wingman: 1 query                                                   │
│   ?x IS objective-metric, ?x USED-FOR ml/regression-problems       │
│   objective metrics used for regression problems                   │
│   7 rows: 📏 RMSE · 📏 R^2 | R2 · 📏 ME · ...      Open in Query ▸  │
│ [ e.g. Which metrics should I minimize for regression? ] [ Ask ]   │
└────────────────────────────────────────────────────────────────────┘
```

### 18.1 Principle (D28)

**Wingman writes queries, MindForger answers.** The LLM never computes a result or a count - MindForger runs every
query (exact, explainable, editable in the Query tab). It is the P5 "NL > CAVE-Q agent" of SM_ONTO_MODELING §7.4
without tools: one structured request, validation, at most one retry.

### 18.2 Request (`SemanticSuggester::questionRequest`)

* System prompt: write queries only in the given syntax, 1 query (at most 3), never answer yourself.
* Syntax w/ `<placeholders>` and the rule "no WHERE, AND, OR, SELECT, comments or placeholders".
* The used vocabulary (most used first, ≤ 60 per kind): classes w/ `extends`, relationships w/ reverses, attributes
  w/ enum values - each w/ its label and description (v1.3 pays off here).
* **IDs Wingman cannot know**: Notebooks w/ semantic memory and the most frequent targets of relationships (ID: name).
* **Examples as question > query pairs generated from the user's data** (the most used class, relationship + target,
  enum value, a Notebook) - small models copy examples, not grammars.
* No Note text: the question, the Ontology and names of frequently linked Notes. A cloud provider is confirmed first.
* JSON schema output `{queries: [{query, why}]}`.

### 18.3 Validation and retry (`SemanticSuggester::questionAnswers`)

* Placeholder brackets are unwrapped (`<language-model>` > `language-model`).
* Every query is run; a parser error or an **unknown class, relationship or attribute** is an error - "'architecture'
  is an attribute - use ?x HAS architecture: \<value\>" tells Wingman exactly what to fix.
* Failed queries go back once w/ their errors (presenter); what still fails is shown w/ the error.
* Constants may be IDs, aliases or exact (unambiguous) names of Notebooks and Notes - for people too.
* Names are facts (`mf/name`), so "What is Solar?" becomes `?x HAS mf/name ~ solar` - Ask works in repositories w/o
  any semantic memory too.
* Cloud requests (OpenAI, OpenRouter) send no `temperature`: reasoning models accept only the default; the schema
  constrains the answer. Local Ollama requests use temperature 0.

### 18.4 Measured (weakest hardware, D27)

`qwen3.5:2b` on the CPU-only laptop, `~/mf-dev-2026`: the first prompt version (grammar only) answered 1 of 5
questions; with data-driven examples, unknown-term validation and the retry **5 of 5** got a correct query
(7 regression metrics, 5 encoder models, 34 incomplete Notes, the 6 arXiv-linking ML Notes; "loss functions for
classification" used the broader `objective-function`), ~40 s per question. Two questions from another area of the
repository: "Notes modified since 2026-12-15" correct, "books on my gift lists" a valid but wrong query
(`?x IS book, ?x IS gift-list` - 0 rows; the query is visible and editable, so the user sees why). **6 of 7** overall.
On the standard GPU (RTX 4070, D27) the same request takes seconds and a bigger model can be used (SM_LOCAL_MODELS.md).

### 18.5 Code

lib: `SemanticSuggester::questionRequest/questionAnswers`, `SemanticAnswer`, `Semantics::canonical` (names);
app: `SemanticQueryDialog` (tabs, transcript, `signalAsk`, `showAnswers`), `MainWindowPresenter::slotAskSemantics`
(Wingman availability, cloud confirmation, worker thread, retry).

### 18.6 Progress, stop, and what happens when the user goes away

The Ask tab shows the question at once, the running step (*1. Read your terms › 2. Ask Wingman › 3. Run queries*), the
model, elapsed seconds and *Stop*. The bar is animated: nobody knows how long the LLM will take, so there are no percents.

| While Ask is running, the user... | What happens |
| --- | --- |
| switches to Query | the request goes on, the tab title says *Ask (running)*, then *Ask (answered)* until it is opened |
| closes the dialog | the request goes on, the status bar tells that the answer is ready, it is in the Ask tab |
| presses *Stop* | the HTTP request is aborted (within a second or so), the question stays in the line |
| opens another workspace, saves Preferences, exits | the request is stopped |
| starts another Wingman action | refused w/ "Wingman is busy" - one request at a time |

*Suggest Missing Values* and *Classify List Items* have a modal progress dialog w/ *Stop* (nothing they work w/ can be
changed meanwhile); suggestions made before the stop are kept. Wingman Chat has *Stop*, closing it stops the request.

Things which run in the UI thread are limited: a query (`SemanticQuery::MAX_MILLISECONDS`, an error instead of
incomplete rows) and the listing of models in Preferences (`Wingman::LIST_MODELS_TIMEOUT_SECONDS`).

Code: `CommandWingmanChat::stop` (flag checked by the cURL progress callback, or a timer of the Qt network request),
`MainWindowPresenter::runWingmanRequest/slotStopWingman`.

---

## 19. v1.5: Integrity of references

A user must never reference something else than they think. Notebooks, Notes, classes and free entities used to
share one namespace and Notebooks and Notes won silently: w/ `laptop.md` in the repository `x IS laptop` meant the
Notebook and no class was defined.

### 19.1 Rules (D30)

1. **Explicit in the file** - a class is always `cls/laptop`.
2. **Visible in the UI** - every thing is shown w/ its kind and ID.
3. **Ask when ambiguous** - more candidates are offered, not chosen from.
4. **New things are announced** - a typo must not quietly become a new entity.
5. **A reference never changes its target by itself** - what can't be resolved safely is reported as broken.

| Situation | Before v1.5 | Rule | Status |
| --- | --- | --- | --- |
| Notebook w/ the ID of a class | `IS laptop` means the Notebook | `cls/` makes it impossible | done |
| Note `ml/rmse` deleted, another "RMSE" created | old references point to the new Note | ask whether it is the same thing, otherwise a new ID | done (§21) |
| `person.md` added while `person/alice` is a free entity | it becomes a Note or it is flagged as missing | the Notebook gets another ID | done (§21) |
| Ns w/ the same name and a lost `id:` | claims may go to the wrong Note | leave them unattached and report it | done (§21) |
| `ml.md` + `ml.cave` copied outside MindForger | both are `ml`, the last loaded one wins | report it, the user chooses which one keeps the ID | done (§21) |

### 19.2 Class IDs (D29, D32)

* `cls/<name>` is written after `IS`, `EXTENDS` and `EXTENDED-BY` - what the user types there w/o the prefix is
  a class and the prefix is shown immediately, before saving. Elsewhere `x MENTIONS cls/laptop` is the class and
  `x MENTIONS laptop` is the Notebook (or a free entity).
* Generated classes keep their own prefixes (`mf/note`, `mf-type/action`).
* Class-only attributes hold plain names: `class`, `extends`, `subject-class`, `object-class`, `children-are`,
  `item-class` - they can't mean anything else.
* Queries accept both `?x IS cls/laptop` (suggested) and `?x IS laptop`.
* Files written before v1.5: `IS laptop` is read as `IS cls/laptop`, and so is the subject of a frame which is
  not a Notebook, Note or `a/b` ID and has `EXPECTS` or `EXTENDS` (`laptop EXPECTS ram`). The file is
  rewritten when its Notebook is saved.
* A Notebook or Note can't be a class just by its ID. A Note **defines** a class by `IS mf/class` + `class: name`.
* Free entities are not prefixed: `person/alice` is readable, the UI tells the kind. In the raw file a Note
  and a free entity can't be told by the ID only.

### 19.3 Kinds of things in the UI (D31)

Every thing is shown as `<kind icon> <class icon, if any> <name> · <ID>`:

| Icon | Kind | Example |
| --- | --- | --- |
| 📓 | Notebook | `📓 Machine Learning · ml` |
| 📝 | Note | `📝 📏 RMSE · ml/rmse` (📏 is the icon of its class) |
| 🏷 | class | `🏷 laptop · cls/laptop` |
| ☑ | list item extracted from a Note | `☑ gift/thermos` |
| ◌ | free entity - exists in claims only | `◌ person/alice` |
| ⚠ | missing Note - the Notebook exists, the Note does not | `⚠ ml/gone` |
| ❓ | shared ID - more Notebooks or Notes have it (§21) | `❓ ml/rmse` |

* The **legend** (icon + word) is always visible below the list: Relationships tab (view and edit) and the
  Suggestions tab; Recall by Semantics has it in the Help tab (D48). Its tooltip explains every kind w/ an example.
* The **tooltip** of every thing says its kind, name, Notebook and the meaning of the class icon in words.
* Attribute values are shown as they are - the text `laptop` in a query result never looks like a Notebook.

### 19.4 Code

lib: `CaveId::classId/className/objectId/isReserved`, `ThingKind` + `Semantics::getKind`,
`CaveOutlineRepresentation::attach` (files before v1.5), `SemanticQueryResult::things`;
app: `TermLook::thing/thingTooltip/legend` (one place for the icons and their explanation).

---

## 20. v1.6: Ontology management

*View > Ontology* is the start point. The Ontology Notebook stays an ordinary Notebook which the user can edit,
rename, refactor or delete by mistake - and the dialog can always get it right again.

### 20.1 Which Notebook is it (D33)

* The Notebook w/ tag **`mindforger-ontology`** (like `mindforger-home`). File name and title are up to the user.
* MindForger writes `IS mf/ontology` to its `.cave` file, so queries and CAVE tools see it. It follows the tag:
  two sources of truth could disagree. Only plain Markdown repositories, which can't save tags, read it back.
* A new one is `memory/mindforger-ontology.md` (`-1`, `-2`, ... if the file exists - user's files are never reused).
* Definition Notes work in **any** Notebook. The Ontology Notebook is where new ones are added; if a term is defined
  more than once, the definition in the Ontology Notebook wins, otherwise the first one.

### 20.2 States (D34)

| State | New terms | What the dialog offers |
| --- | --- | --- |
| ready | defined in the Notebook | Open, Change..., Repair |
| missing | the first one creates the Notebook | Create, Choose... |
| deleted - there is one in limbo | not defined | Restore (a copy, limbo keeps the file), Create, Choose... |
| more than one (copied files, Git merge) | not defined | Choose... |
| single file mode | not defined | - |

* *Deleted* is a state of its own, because a new empty Notebook would silently replace user's labels, colors and templates.
* *Choose* lists marked Notebooks and Notebooks w/ definitions. The chosen one gets the tag, the others lose it.
* When terms are not defined, claims are still saved and claim editors show a warning w/ the reason.

### 20.3 Repair (D35)

| Problem | Repair |
| --- | --- |
| section is missing | add the section Note |
| term is used, but not defined | add its definition Note, w/ the claim which uses it as the example |
| the same, but the name is almost the name of a known term (`USE` / `USES`) | as above, but not ticked: "did you mean" |
| definition does not say which term it defines | reported only |
| term is defined more than once | reported only (the ignored definition) |
| term is defined outside of the Ontology Notebook | reported only, it works |

Nothing is written before the user confirms ticked rows. Existing Notes are never changed, moved or deleted, so
the repair can be repeated at any time.

### 20.4 Define and Customize

*Define* (undefined term) and *Customize* (standard term) add the definition Note and open it. It starts w/ the current
settings (`price` stays `money`), because a definition replaces the standard one. The standard description applies
until the Note has its own text.

### 20.5 Code

lib: `Semantics::getOntologyState/getOntology/getOntologyCandidates/createOntology/define/checkOntology/repairOntology`,
`SemanticVocabulary::definedTerms/toDefinition`, `Memory::findDeletedOntology/restoreOntology`;
app: `OntologyDialog`, `OntologyNotebookTab` (ask only), `MainWindowPresenter::slotOntology*` (make changes).

---

## 21. v1.7: Safe references

Files are edited, copied, renamed and merged outside of MindForger. When it is not certain what a claim belongs to,
MindForger keeps the claim as it is, shows it in *View > Ontology > References* and waits. It never writes anything
because of such a problem before the user decides.

### 21.1 Whose claims are these

| The `.cave` frame of a Note | Result |
| --- | --- |
| one Note has its `mf/id` | attached, whatever the name is |
| more Notes have the id (copied text) | attached if just one of them has the name, otherwise detached |
| no Note has the id, one Note w/o id has the name and no other frame wants it | attached (older MindForger dropped ids) |
| the name is not unique, or it is gone | **detached** |
| Git merge: two Notes w/ one ID, claims of each are complete | split by `mf/id`, IDs `ml/rmse--<note id>`; references are asked |
| Git merge conflict: claims of two Notes are mixed | **detached** as a whole |

* A detached frame is written back w/ `mf/detached: true`. From then on it is attached only by its id or by the user -
  a Note created later w/ the same name does not get the claims by accident.
* If Notes share an id and its claims are detached, all of them get new ids on save, otherwise one of them would match
  after the next start.
* **Plain Markdown repositories** can't save ids. Notes w/ the same name are told by `mf/occurrence: 2/3`, which is
  used only while the number of such Notes is the same. Known limit: reordering them in another editor can't be detected.

### 21.2 What does this ID mean

| Situation | Until the user decides | Decisions |
| --- | --- | --- |
| **shared ID** - `ml.md` + `ml.cave` were copied | the ID means none of them; every copy uses `ml--<hash>`, files are not changed | which one keeps the IDs; the others get new ones and claims among their own Notes follow |
| **same name** - `ml/rmse` is used by claims, nothing has it, and a new "RMSE" is there | the new Note is `ml/rmse--<id>` | the same thing / another thing / remove the claims |
| **missing** - `ml/gone` is used by claims | shown as ⚠ | which Note is it / remove the claims |
| **detached** claims | kept in the `.cave` file | which Note gets them / remove the claims |
| **lost file** - `ml.cave` w/o `ml.md` | the file is not touched; a new Notebook is never named `ml.md` | which Notebook gets it / move it to limbo |

* `person.md` never takes `person` while `person/alice` is used, so a free entity does not become a missing Note.
* IDs in claims are objects of relationships (w/o classes and `EXPECTS` terms), the object in `children-claim` and values
  of `ref` attributes. Everything a claim refers to gets a persistent ID w/ the claim.
* The file of a lost `.cave` is moved to limbo after its claims are taken over. A repository w/o limbo renames it to `.cave.bak`.

### 21.3 Code

lib: `CaveOutlineRepresentation::attach` (§21.1), `Semantics::refresh/isTaken/visitReferences` (§21.2),
`semantic_references.cpp` - `Semantics::checkReferences/resolveReference`, `Memory::resolveReference/findLostFiles`;
app: `OntologyReferencesTab` (asks), `MainWindowPresenter::slotOntologyResolve` (checks files, saves), `ClaimsPanel` (warning).

---

## 22. v1.7: Ontology dialog

| Tab | What it is for | Buttons |
| --- | --- | --- |
| Terms | all relationships 🔗, attributes 🔶 and classes 🏷 - filter by text and kind | Find Uses, Define / Customize / Open Definition |
| Ontology Notebook | which Notebook is the ontology, what is missing in it (§20) | Repair, New Taxonomy..., Open, Change... / Create, Restore, Choose... |
| References | what waits for a decision (§21) | Apply, Open |
| Suggestions | review of Wingman suggestions (§16) | Accept, Reject |
| Help | what the tabs are for, how to create, use and change a taxonomy, icons of terms and things (D61) | - |

* Tabs (but *Help*) share `OntologyTab`: one line of help, table, details of the selected row. A tab title has the number of things to do.
* *Terms > Find Uses* (button and context menu) opens *Recall by Semantics* w/ the query of the selected term, e.g.
  `?x HAS mf/broken-link: ?value`.
* *View > Ontology* (Ctrl+Shift+G) opens the dialog; like other views, it is not available while a Notebook or Note is edited.
* *Notebook > Make Ontology* makes the viewed Notebook the ontology and asks first if there is another one. Unlike
  *Make Home* it is not a toggle: w/o any Ontology Notebook the next new term would create an empty one.
* **One button row** at the bottom: buttons of the current tab and *Close*.
* **Width**: one column takes the space which is left, other columns are limited and elided; the full text is in the
  details. Label and name share one column (`used for · USED-FOR`), the kind is an icon explained by the filter buttons,
  its tooltip and the details. The path of the Ontology Notebook is a tooltip, only its file name is shown.

---

## 23. v1.8: Completion

| Position | Offered |
| --- | --- |
| `?x ...` | `HAS`, `IS` and relationships; generated ones too, but only in queries |
| `HAS ...`, quick-add of an attribute | attributes |
| `HAS direction: ...` | values of an enum, true/false, classes or things (by the datatype) |
| `IS ...`, `EXTENDS ...` | **classes only** - a Note is never offered there |
| `USES ...` and other relationships | Notebooks, Notes and entities; instances of the `object-class` first, and right after the space |

* Any part of the name, label or ID is enough, case and hyphens do not matter: `IS eval`, `USES rmse`. Order: the
  beginning of the name, the beginning of a word, the inside of a word; then what fits, then the most used.
* Down + Enter or a click picks a proposal, Tab picks the first one, Enter alone keeps what was typed.
* **Upper case**: `has` > `HAS` when the word is finished by a space (or the query is run). Names, values, quoted texts
  and unknown words are never changed.
* **New terms** are announced in the row: *did you mean evaluation-metric? new class, it will be added to
  the Ontology on save*. Only defined terms are suggested, because an undefined one might be a typo as well.
* **Used, but not defined** terms are not new: the definition might be in a Notebook which is not here now, and an empty
  one in the Ontology would win over it later. Save leaves them alone (D43), the row says *class is used, but not
  defined*, and the user defines them in *Ontology* (*Define*, or *Check & Repair*).
* **Duplicates**: a claim w/ the same relationship (attribute), object (value), negation and contexts is not added again -
  its row is selected and the typed text is kept. `@src:` is only the provenance, so a claim which is suggested already is
  to be accepted or rejected. A row which is edited to be the same is marked in the row. Save drops
  only identical claims; if the source, tags, confidence or a comment differ, both are kept and the user decides.
* *Pick Notebook...* and *Pick Note...* are disabled for `IS` and `EXTENDS`.
* **Pick Class...** shows the taxonomy as a tree (a class w/ more parents is below each of them) w/ descriptions and
  uses. A name which does not exist can be used as a new class (*Use New Class*) w/ its parent (*Extends*). The dialog
  changes nothing: the row says *new class extending measure, it will be added to the Ontology on save* and
  `EXTENDS` becomes a claim of the new definition. The parent of an existing class is changed in its Note only.

lib: `SemanticCompletion` (context, candidates, ranking, upper case), `Semantics::findSimilar`,
`Semantics::getClassTree/getParentClasses`, `commit(..., newClassParents)`;
app: `PickClassDialog`, `SemanticCompleter` (one popup for the Query line, quick-add lines and cells), `ClaimsPanel::getNewTermNotice`.
