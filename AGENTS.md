# AGENTS.md

Instructions for AI coding agents (Claude Code, Copilot, ...) working on
MindForger - the thinking notebook and Markdown IDE (C++/Qt desktop application
for Linux, Windows and macOS).

## Principles

- **KISS** - the simplest change that solves the problem; keep changes small
  and focused on the request.
- **DRY** - reuse existing classes, functions, dialogs and icons before writing
  new ones; extract shared code instead of copying it.
- **YAGNI** - no speculative features, options, abstractions or "for later"
  code; build what is asked now.
- **Clean code** - readable names, short functions, no dead code, comments
  explain *why*. Prefer clarity over cleverness; optimize only when measured.
- Handle errors and corner cases (`nullptr`, empty collections, read-only
  Notebooks, missing files).
- Follow the existing code: find the closest similar feature and mirror its
  structure, naming and style.

## Working with the maintainer

- **Ask** when a decision is the maintainer's preference (UX, naming, labels,
  behavior trade-offs) - give options with a recommendation. Do not ask about
  things the code or these instructions answer.
- Use **exactly** the names, labels and accelerators the maintainer specifies.
- **Never commit, push or create branches** unless explicitly asked for that
  particular change - an answer to another question is not a permission, so
  never bundle "commit" into an option of a multiple-choice question. Leave
  changes in the working tree and say so.
- **Changelog**: add an entry to `Changelog` (top, unreleased version section)
  for every user-visible feature, enhancement or fix. Do NOT add entries for
  internal work (CI, build, refactoring) or for fixes of regressions which were
  never released - say in one line that the entry was skipped and why. Before
  skipping a follow-up fix, check that its parent user-visible fix has an entry.
- **l10n**: wrap user-visible strings in `tr()`, but do NOT run `make l10n*`
  targets - translations are refreshed at release time. Mind the nerd and normal
  terminology (see *UI terminologies* in Architecture).
- **Never create files or directories outside of this repository** (siblings like
  `../mindforger-sanitize`, `$HOME`, ...), neither by a command nor by a `Makefile`
  target or script which you write. Build output belongs to a directory inside of the
  repository which is in `.gitignore` and which `make clean` deletes, temporary files
  to the scratchpad of the agent or `/tmp/mf-unit-*` of tests. Delete what you created
  when you are done.
- Do NOT run the application to test UI changes - a clean build plus green
  library tests is sufficient.

## Build and test

Run from the repository root (qmake generated `Makefile`s already exist):

```bash
make -j8                                          # build lib/ and app/ (incremental)
cd lib/test && make -j8                           # build lib/ + unit tests (incremental)
cd lib/test/src && ./mindforger-lib-unit-tests --gtest_filter='NoteTestCase.*'
cd lib/test/src && ./mindforger-lib-unit-tests    # all unit tests
```

- A change is done when it compiles **without warnings** and the relevant tests
  pass.
- Semantic memory only: `--gtest_filter='CaveTestCase.*'` (~1 s), Navigator:
  `'KnowledgeGraphTestCase.*'`. Tests use fixed `/tmp/mf-unit-*` paths: never run 2
  instances at the same time.
- **Before you hand over sources** (the maintainer pushes them as they are) run
  `cd build && make verify` **after your last edit**, comments and tests included, and
  fix what it finds. It is what the CI job `verify` runs: `lint-style` (added lines: 88
  columns, tabs, trailing whitespace), `lint-tidy` and `test-lib-sanitize` (ASAN, UBSAN
  and leaks, `TEST='CaveTestCase.*'` selects tests). Say in the summary that it passed,
  or why it was not run.
- Do NOT set `LINT_BASE`: the default `origin/master` is what CI compares with, also for
  branches made from `dev/*`. The same code can pass against `dev/3.0.0` and fail in CI,
  because Git chooses other lines as the added ones.
- `test-lib-memcheck` is Valgrind. Sanitizer build is in `build/sanitize/` (ignored by
  Git, deleted by `make clean`).
- GUI tests (focus, keyboard, switching of views) are in `app/test/qt/gui_test.cpp`:
  `cd build && make test-app` builds the application and runs them offscreen w/ their
  own `HOME` and repository (Linux only). They are not a part of `make verify`.
- `build/Makefile` is the Swiss knife for everything else (`cd build && make
  help`): `build-dev`, `test-lib` (clean full rebuild - slow), `l10n-*`,
  `api-reference` (Doxygen - always build docs using this target), `distro-*`,
  `releng-*`.

## Architecture

- `lib/` - Qt-free core library (`lib/src`): `model/` (Outline, Note,
  NotebookTree, Tag, ...), `mind/` (`Mind` facade, memory, AI, ontology),
  `representations/` (Markdown/HTML/CSV), `config/`, `persistence/`, `gear/`
  (utilities).
- `lib/test/` - gtest unit tests (`lib/test/src/<area>/*_test.cpp`).
- `app/` - Qt application (`app/src/qt`) using MVP: `*_view`, `*_presenter`,
  `*_model`; dialogs in `app/src/qt/dialogs`, widgets in `app/src/qt/widgets`.
- `deps/` - dependencies (own build styles), `licenses/` - their licenses,
  `doc/` - Markdown user documentation.
- **Put logic into `lib/`** (testable w/ gtest) and keep `app/` a thin UI layer.

Code vs. UI terminology:

| Code           | UI                |
|----------------|-------------------|
| `Outline` (O)  | Notebook          |
| `Note` (N)     | Note              |
| `NotebookTree` | Notebook shelf    |
| `Organizer`    | Eisenhower matrix / Kanban |
| `Orloj`        | central view switching facets (Notebook list, Note view, ...) |

UI terminologies - **every** UI language has two, the user chooses one in the
configuration (`isUiNerdTargetAudience()`), `app/src/qt/i18nl10n.cpp` loads it:

- **nerd** (`mindforger_nerd_<lang>.ts`) - MindForger thinks like a mind. Strings in
  the source code (`tr()`) are written in the **nerd** terminology.
- **normal** (`mindforger_<lang>.ts`) - terms common in other applications.

| Nerd = source code       | Normal                       |
|--------------------------|------------------------------|
| Mind (1st menu)          | Knowledge                    |
| Recall (menu and items)  | Find                         |
| Learn                    | Open                         |
| Remember                 | Save                         |
| Adapt                    | Preferences                  |
| Remind                   | Recent                       |
| Forget                   | Delete (Notebook: Deprecate) |

- The maintainer may use either terminology: *Knowledge/Semantics* and
  *Mind/Semantics* are the same menu item, *Find* is *Recall*. It is not a request to
  rename anything - find the item in the source code by its nerd name.
- A new string which is not translated yet is shown as is, i.e. **nerd** also in the
  normal UI (*Recall by Semantics* among *Find ...* items). An empty translation in
  `mindforger_en.ts` means "use the source string", therefore `make l10n-check` does
  NOT detect it.
- When you add or change a string with a nerd term, name it in your summary together
  with its normal wording (`Recall by S&emantics` > `Find by S&emantics`), so that the
  maintainer can add it to the catalogs when l10n is refreshed.

Key places in `app/src/qt`:

- `main_window_presenter.cpp` - action handlers (`doAction*()`) and dialogs.
- `main_menu_view.cpp` - menu actions (create, add to menu, enable/disable in
  `showFacet*()` methods); `main_menu_presenter.cpp` - action wiring.
- `main_toolbar_view.cpp` - main toolbar.
- `orloj_presenter.cpp` - facets (which view is shown).
- `app/mf-resources.qrc` - icons and resources (`app/resources/`).

Semantic memory (attributes and relationships of Notebooks and Notes, ontology,
queries; `.cave` file next to `.md`):

- `lib/src/representations/cave/` - parser, writer and load/save of `.cave`;
  `lib/src/model/semantic_frame.h` - claims owned by `Outline` and `Note`.
- `lib/src/mind/semantics/` - `Semantics` is the facade (IDs, index, facts,
  ontology, `commit()`) whose methods are in `semantics.cpp` (index, IDs),
  `semantic_facts`, `semantic_classes` (taxonomies, templates), `semantic_ontology`,
  `semantic_extraction` (anchors, list items, suggestions) and `semantic_references`
  `.cpp`. `semantic_vocabulary` terms, `semantic_query` queries,
  `semantic_rules` extraction w/o AI, `semantic_suggester` Wingman prompts,
  `wikidata` suggestions from Wikidata, `semantic_ner` named entity recognition.
  Answers of a model are always checked against the text and the vocabulary.
- MindForger never connects anywhere unless the user asks for it by an action.
- `lib/src/mind/ai/llm/` - `OpenAiCompatibleWingman` is the client of OpenAI,
  OpenRouter and ollama, subclasses only say what differs.
- `app/src/qt/semantics/` - `SemanticsPresenter` (actions, Wingman and Wikidata
  requests), `ClaimsPanel` (view and editor), `OntologyDialog`,
  `SemanticQueryDialog`, `NerDialog` > `NerReviewDialog`; `TermLook` is the only place
  which renders terms.
- HTTP: `lib/src/gear/http_utils` (cURL on Linux, Qt Network on Windows and macOS -
  change both). Requests run in a worker thread: use `runWingmanRequest()` or
  `readWikidata()` of `SemanticsPresenter`, ask `confirmRemoteProvider()` before text
  or names of Notes are sent, and do not let an exception leave the worker.
- Generated and derived claims are **never** stored (only *Write CAVE* writes them
  tagged `#mf/generated`, they are dropped on load); `#suggested` claims are not
  facts. Uncertain references are reported to the user, never guessed.
- Call `Semantics::invalidate()` after a change of the model outside of
  `Memory`; the index and facts are rebuilt lazily (facts take ~1 s on 25k Notes).
  `invalidate(outline)` is 3x faster, use it only if no other Notebook was changed.
  Everything new in the index must be covered by `semantic_index_test.cpp`: the index
  of a changed Notebook must be the same as the one made from scratch.
- What the parser does not understand must survive load + save: every change of
  the parser or writer needs a round trip test.
- Do not add features to `main_window_presenter.cpp` and `claims_panel.cpp`: they are
  too big, prefer a new file. Tests are in `lib/test/src/semantics/` by module, all of
  them are `CaveTestCase` and share `semantic_test_utils.h`.
- Say "semantic memory" and "relationship type", see `SM_GLOSSARY.md`.
- Technical documentation is in `skunkworks/semantic-memory/` (~60k words). Do NOT
  load all of it: open its `README.md` (index and backlog) and then only the section
  you need, e.g. `grep -n '^##' skunkworks/semantic-memory/SM_DESIGN.md`. Design
  changes are recorded in its decision log (§13); do not renumber its sections, code
  comments refer to them.
- `skunkworks/` is a **private** Git repository checked out inside of this one, which
  ignores it. It might be missing (public clones): work without it then. Never copy
  its content to the public repository, and commit to each repository separately.

Knowledge Graph Navigator (`SM_SPIDERS.md`, budgets in its §10):

- `lib/src/mind/knowledge_graph` - what is shown (nodes, lines, groups, limit);
  `knowledge_graph_layout` - where (rings for lists, forces for others). No Qt there.
- `app/src/qt/navigator/` - `NavigatorView` with nodes and edges;
  `navigator_presenter` - what is in the middle (`central`), the way back (`trail`)
  and what is shown next to the graph (`shown`). These 3 are different things.
- Nodes have a fixed size, the number of nodes is what adapts to the window.
- Never call `Semantics::getFacts()` there (~1 s), `getFactsAbout()` is enough.

Checklists:

- **New menu action**: declare in `main_menu_view.h`, create + add to menu +
  enable/disable it in every `showFacet*()` where its siblings are in
  `main_menu_view.cpp`, connect it in `main_menu_presenter.cpp`, implement
  the slot in `main_window_presenter.{h,cpp}` (semantic memory: in
  `semantics/semantics_presenter.{h,cpp}`). Accelerators (`&`) must be unique
  within the menu; check shortcut collisions w/ `grep -rn 'Key_<X>' app/src`
  (including `MF_WIP` code).
- **New source file** (prefer reusing existing classes): `app/` file goes to
  `app/app.pro`; `lib/` file goes to `lib/lib.pro`; new test file goes to
  `lib/test/src/src.pro`.
- **New icon**: SVG in `app/resources/...` registered in `app/mf-resources.qrc`;
  match the style of neighboring icons; keep license/author metadata of icons
  derived from existing ones.

## Code style

Full style guide: `CONTRIBUTING.md`; reference code style: `lib/src` and
`app/src/qt/mindforger.cpp`. Essentials:

- C++14 (no newer features); portable to Linux, Windows, macOS.
- Qt 5 primary, keep Qt 6 compatible (`QT_VERSION_CHECK` guards).
- 4 spaces, no tabs, no trailing whitespace, lines at most 88 columns.
- `CamelCase` classes, `lower_case_with_underscores` file names, `.h`/`.cpp`.
- Comments start with a lowercase letter.
- `MF_DEBUG` for debug output.
- `_WIN32` for Windows specific code, `__APPLE__` for macOS specific code.
- Unfinished features are guarded by `MF_WIP`.

## Tests

- gtest; every test has `// GIVEN`, `// WHEN` and `// THEN` sections, `THEN`
  has at least one assert.
- Deterministic tests; use the existing sandbox helpers (e.g. `TestSandbox` in
  `lib/test/src/test_utils.h`) or `/tmp/mf-unit-*` directories.
- Add tests for every new/changed `lib/` behavior and for every fixed bug.
- Pure Qt UI wiring (menus, dialogs, presenters) is verified by a clean build, bugs of
  focus, keyboard and switching of views by a GUI test.
- Use text like DONE, ERROR, WIP in output - never Unicode marks like ✓ or ✗.

## Git

- Conventional commits with an emoji, lowercase gerund description:
  `type(scope): emoji description`, e.g. `fix(l10n): 🐞 fixing terminology`.
  Types: `feat` ✨, `enh` 🌟, `fix` 🐞, `refactor` ♻️, `perf` ⚡, `test` 🧪,
  `docs` 📚, `build` 🏗️, `chore` 🧹.
- Release development branch: `dev/MAJOR.MINOR.PATCH` (e.g. `dev/2.7.0`), PRs
  target `master`.
- Topic branches: `bug-NUMBER/description`, `feat-NUMBER/description`,
  `doc-NUMBER/description`.

## Releases

- Semantic versioning `MAJOR.MINOR.PATCH`, Git tags `vMAJOR.MINOR.PATCH`.
- `lib/src/app_info.h` is the only version source - propagate it to the
  packaging files with `cd build && make releng-version-set` (check with
  `make releng-version-find`).

## CI and security

- CI: GitHub Actions in `.github/workflows/` (Ubuntu, macOS, Windows, Snap,
  Flatpak) and AppVeyor (Windows) in `appveyor.yml`.
- Never commit secrets or credentials; use environment variables and GitHub
  Actions secrets.
- Validate and sanitize external inputs.
- Add the license of every new direct dependency to `licenses/`.
