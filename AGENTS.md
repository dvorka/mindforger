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
  targets - translations are refreshed at release time.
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

Key places in `app/src/qt`:

- `main_window_presenter.cpp` - action handlers (`doAction*()`) and dialogs.
- `main_menu_view.cpp` - menu actions (create, add to menu, enable/disable in
  `showFacet*()` methods); `main_menu_presenter.cpp` - action wiring.
- `main_toolbar_view.cpp` - main toolbar.
- `orloj_presenter.cpp` - facets (which view is shown).
- `app/mf-resources.qrc` - icons and resources (`app/resources/`).

Checklists:

- **New menu action**: declare in `main_menu_view.h`, create + add to menu +
  enable/disable it in every `showFacet*()` where its siblings are in
  `main_menu_view.cpp`, connect it in `main_menu_presenter.cpp`, implement
  the slot in `main_window_presenter.{h,cpp}`. Accelerators (`&`) must be unique
  within the menu; check shortcut collisions w/ `grep -rn 'Key_<X>' app/src`
  (including `MF_WIP` code).
- **New source file** (prefer reusing existing classes): `app/` file goes to
  `app/app.pro` AND `app/test/qt/mindforger-gui-tests.pro`; `lib/` file goes
  to `lib/lib.pro`; new test file goes to `lib/test/src/src.pro`.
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
- Pure Qt UI wiring (menus, dialogs, presenters) is verified by a clean build.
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
