# MindForger Semantic Memory: Technical Documentation

Semantic memory = attributes and relationships of Notebooks and Notes, stored next to the Markdown in `.cave` files
(inspired by [CAVE](https://mirekrusin.com/cave/cave-book.pdf)), with an Ontology, queries, extraction rules and Wingman
suggestions. Branch `feat-1616/cave-semantics`, issue #1616.

## Status

**v1.7 implemented** (2026-12-22): v1.0 attributes and relationships, v1.1 semantic query + class templates + backlinks,
v1.2 extraction rules + Wingman suggestions + review, v1.3 Ontology as documentation, v1.4 *Ask* - questions in natural
language turned into queries, v1.5 explicit classes (`cls/`) and kinds of things, v1.6 Ontology management,
v1.7 safe references and one Ontology dialog.
Library tests 244/244 (49 CAVE tests).

**Standard hardware: NVIDIA RTX 4070 12 GB** (D27). CPU-only laptops are the weakest case: everything runs there, slower,
but no design is compromised for small CPU models.

## Documents

| Document | What | Read it when |
| --- | --- | --- |
| [SM_GLOSSARY.md](SM_GLOSSARY.md) | the terms and the naming rules - MindForger vs. RDF / OWL vs. CAVE side by side, open naming decisions | you **write** UI text or docs |
| [SM_USER_DOC.md](SM_USER_DOC.md) | step-by-step guide on the ML Notebook (+ [diagram](SM_USER_DOC.png), source [SM_USER_DOC.dia](SM_USER_DOC.dia)) | you want to **use** it |
| [SM_DESIGN.md](SM_DESIGN.md) | design, decision log (D0-D24), implementation checklist, per-version sections §15-§17 | you want to **change** it |
| [SM_QUESTIONS.md](SM_QUESTIONS.md) | decisions taken during implementation (I1-I57) | you wonder **why** it is built this way |
| [SM_LOCAL_MODELS.md](SM_LOCAL_MODELS.md) | which local models to use on a CPU-only and a GPU machine - measured and estimated | you **set up Wingman** |
| [SM_RESEARCH.md](SM_RESEARCH.md) | the original research Notebook: goals, examples, CAVE notes, vision | you want the **vision** |
| [SM_ONTO_MODELING.md](SM_ONTO_MODELING.md) | modeling methodology, case studies (anonymized), CPU-only measurements, automation tiers | you **model** a Notebook or automate extraction |
| [SM_MODELING_INDATA_VS_ONTOLOGY.md](SM_MODELING_INDATA_VS_ONTOLOGY.md) | where to define classes: in the Notes, or in the Ontology - pros, cons, open questions | you **decide** the modeling strategy |
| [SM_TAXONOMIES.md](SM_TAXONOMIES.md) | trees of classes in the Ontology (ML, road cycling, ...), the path up to the root, `IS` + `ABOUT`: design, checklist, open questions | you **write** a taxonomy, or decide how they work |
| [SM_KNOWN_ISSUES.md](SM_KNOWN_ISSUES.md) | what works as designed, but can surprise: `IS` vs. `ABOUT` up to the root, more `/` in a name | something **looks wrong** |
| [aac/cave/](../aac/cave/) | the CAVE book (PDF + text for grep) - local reference copy which is not in Git, see I31 | you need CAVE syntax |

## Backlog: open questions, pending work, vision

The single list of what is not done. The documents above keep the context; IDs point to it
(D = SM_DESIGN decision, I = SM_QUESTIONS, G/W/P/MD = SM_ONTO_MODELING).

### Open questions for the author

| # | Question | Recommendation |
| --- | --- | --- |
| I43 / O3 | Persist query history and named saved queries (competency questions) in the repository? | yes - they are the regression tests of a semantic memory |
| I44 | Templates of generated types (`mf-type/action EXPECTS mf/deadline`)? | cheap, wait for a use case |
| I51 / O1 | Custom checkbox states (`[w]` planned) and status names (given/idea) for list items? | only when a second Notebook needs it: `status-<char>: <value>` on the O |
| O2 | Re-attach human claims when a list item label is edited (the item ID changes)? | wait for real cases - the claims stay as a foreign frame, never lost |
| I57 | Ontology overview inside the Ontology Notebook view instead of the *View > Ontology* dialog? | keep the dialog unless reading the Notebook is the common path |
| I31 | The CAVE book (no license stated) was committed in `7942e8cd` - keep it in the repository? | no: moved to the git-ignored `aac/cave/`, the PR will be squashed |

### Pending work (planned)

| # | Item | Notes |
| --- | --- | --- |
| P-1 | **CAVE ID rename** (refactoring an ID across all `.cave` files) | §4.1, §10 phase 6; research: "user CAN edit CAVE IDs" |
| P-2 | **G0** - ask for the reverse when a new relationship (verb) is created | generated definitions hint at `reverse`; reverse queries are silent without it |
| P-3 | **G2 / G4** - templates, `mf/missing` and an editor for free entities (`person/x`) | today: claims in `.cave`, *View > Ontology > Suggestions* |
| P-4 | **G3** - `ALIAS` closure in queries | `alias:` attributes work |
| P-5 | **Gold mode + calibration** (I2, §8 of SM_ONTO_MODELING) | the condition for confidence and auto-accept (D17) |
| P-6 | *Suggest* button in the Attributes tab | today: Note / Notebook > Wingman LLM > Suggest Missing Values |
| P-7 | **W4 / W5** - Wingman tool calling, capability detection | every request can be stopped - SM_DESIGN.md §18.6 |
| P-8 | **P1 ontology bootstrap, P4 structure extraction, P6 phrased answers** (counts by MindForger); Ask w/ tool calling (W4) instead of one request + retry; GPU measurements | P5 (Ask) is done - SM_DESIGN.md §18 |
| P-9 | **NER** (I4) - only on a measured gap; first a gazetteer from names and aliases (`MENTIONS person/x #suggested`) | |
| P-10 | Export full CAVE (generated claims) and the load-time projection of the Ontology to standard CAVE (`VERB IS verb`, `REVERSE`) | CAVE CLI / MCP interop; D5, §5.1, §6 |
| P-11 | Production backend: append-only `.cave`, retraction `@ 0%`, compaction, persistent incremental index | §3.3, I30; research axiom "append, compact after 100 writes" |
| P-12 | `ON-SHELF` generated relationship (I28), verb hierarchy `EXTENDS` (I27) | deferred until a use case needs them |
| P-13 | l10n catalogs for the new strings (I29) | `make l10n` at release time |
| P-14 | Quick-add: accept a bare `#rrggbb` as a color value (today `color: #2e7d32` fails to parse - `#` starts a tag) | quoting or the palette editor work |
| P-15 | **Recall by Embeddings** - similar Notes by text embeddings w/ a separate embedding model setting (the old Semantic Search stub was removed: it computed embeddings and dropped them); measured GPU numbers in SM_LOCAL_MODELS.md | reminder in *Recall* menu of `MF_WIP` builds; `embeddinggemma` / `qwen3-embedding:0.6b` |
| P-17 | **"Which one did you mean?"** list for ambiguous names and a notice when a typed target is a new free entity (integrity step 3) | SM_DESIGN.md §19.1 |

### Vision (from the research, not planned yet)

* **Chat interface** - users do not write CAVE: an LLM w/ the Ontology in context writes and asks (P1, P5 are the first
  steps; research: "PEFT LLM for CAVE chat iface").
* **Custom taxonomies w/ order and mode** - workflows as ordered values (scrum: backlog > ready > wip > review > done)
  and **closed** taxonomies that cannot be extended by just writing a claim (`mode: closed` is reserved, §1).
* **Manual embeddings and a proximity graph** - a vector of numeric attributes (created, reads, progress, ...) plus a
  title embedding, calibrated against each other, stored as a property and used for similarity and a proximity graph.
  D20 dropped embeddings for *classification* only (measured); similarity is a different use.
* **CAVE beyond facts** - rules (`=>` derivation), belief history and doubt/fusion, time and trajectories, shapes,
  guards, react, solve; CAVE CLI / MCP integration (non-goals of v1, §1).
* **Vocabulary statuses** (SKOS inspiration: provisional, verified, deprecated) - label and alias already map to
  `prefLabel` / `altLabel`.

### Known limits (by design, documented in the user guide)

* No automatic named entity recognition; things come from claims, rules and accepted suggestions.
* Small CPU models categorize terse list items poorly (≤ 33 %) - suggestions are always reviewed.
* Labels are display only (D23); `subject-class`/`object-class` warn, never block (D24).
