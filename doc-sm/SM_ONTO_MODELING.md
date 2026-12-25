# MindForger Semantic Memory @ CAVE: Ontology Modeling, Extraction & Review

Status: **v0.4 - I1 implemented, CPU tier measured, Ontology as documentation** (2026-12-22) · Companion of `SM_DESIGN.md` (what the
semantic memory *is*) and `SM_RESEARCH.md` (why). This document is about *how a user gets correct semantic data*
into an existing or new repository: modeling practice, automation on **CPU-only and GPU machines**, human review,
UX and architecture. It is the spec of the feature *and* the record of what was built and measured on branch
`feat-1616/cave-semantics`. History: [Appendix A](#appendix-a-changes) (v0.1 review, v0.2, v0.3).

Evidence policy - every number says where it comes from:

* **measured (C++)** - the MindForger engine of this branch on `~/mf-dev-2026` (640 Notebooks, 24.5k Notes);
* **measured (CPU)** - local models on this machine: Intel i7-8550U (4 cores / 8 threads, 2017 laptop CPU, AVX2),
  31 GB RAM, **no GPU**, Ollama 0.40.25, default quantizations (q4 / q8);
* **prototype** - the v0.1 Python prototype (Claude acted as the LLM - a frontier-model upper bound);
* **estimate** - not measured; marked as such.

Names, birthdays and other personal data in the case studies are anonymized (e.g. `person/marketa`).

---

## 0. TL;DR - the methodology on one page

```
              runs on       what                                                   stored                status
 L0 Generated any machine   structure, tags, dates, links, domains, attachments,   nothing (derived)     built
                            broken links
 L1 Rules     any machine   header grammar, anchors (children-are), list items,    nothing (derived) -   built
                            keyword dictionaries                                    only the human's
                                                                                    rules are stored
 L3 LLM       CPU: slow     values of closed-set attributes, item categories        #suggested claims     built (Ollama,
              GPU: fast     (constrained to enums), later: bootstrap, structure,    @src:<model>          OpenAI, OpenRouter)
                            NL query agent
 H  Human     -             model, anchors, keywords, aliases, review               claims (human)        built
```

1. **Start from questions, not from a taxonomy.** 5-10 *competency questions* (CQs) decide classes, verbs and
   attributes; nothing else is modeled (YAGNI). Saved, they are the spec and the regression test.
2. **Rules first - they are the product on every machine.** The user's own conventions (checkboxes, `ABBR: Expansion`,
   the Notebook structure) written down once as rules gave 47 % of the gift categories and all of the ML classes.
3. **Persist decisions, not outputs.** Everything a rule derives is computed on the fly like generated facts, so it is
   never stale and costs no `.cave` churn. The `.cave` holds what only the human knows: anchors, keywords, aliases,
   rejections, accepted suggestions.
4. **Machine claims are suggestions** (`#suggested`, CAVE convention) - not facts until accepted; queries, templates
   and incoming rows ignore them unless asked. A rejection is a CAVE negation and is never suggested again.
5. **Small local models on a CPU can pick, not write - and only with good descriptions.** Measured: a 2-4B model
   completes `direction` of English ML Notes in 12-30 s per Note with 77-87 % accuracy *when the options are
   described* (80 % end-to-end in MindForger), 40 % when they are not; it can't sort terse personal shorthand into ~26 categories (≤ 33 %). So
   suggestions are constrained to closed sets, prompts carry the Ontology descriptions, and the human reviews.
   Embeddings did not classify at all (≤ 28 %). Details in §5.
6. **Privacy first.** Local Ollama is the default; a cloud provider is optional and confirmed before Note text leaves
   the machine.
7. **Aggregation is MindForger's**: *Group by* in *Recall by Semantics* (and `groupCounts` for agents) - LLMs miscount.

---

## 1. Modeling best practices (for MindForger users)

### 1.1 Competency questions first

Write the questions the semantic memory must answer *before* creating any class. Each question maps to a query;
anything that no question needs is not modeled. Example (Gifts):

| # | Competency question | Needs |
| --- | --- | --- |
| CQ1 | What did I give my wife Marketa / Marketka? | entity `person/marketa` + aliases, verb `GIFT-FOR`, `status: done` |
| CQ2 | Which *experiences* (theatre, concerts, trips) did she get? | category taxonomy (`theatre EXTENDS experience`) |
| CQ3 | Open ideas for her next occasion? | `status: todo` |
| CQ4 | Whose birthday is in March? | `person HAS birthday: --03-14` (ISO 8601 recurring date) |
| CQ5 | What HW does Marketa have - gifts **and** laptops? | the *same* `person/marketa` used by two Notebooks |

Keep CQs as saved queries next to the domain's Ontology Notes (query history persistence is ❓ I43 in
`SM_QUESTIONS.md`); run them after a change of rules - a CQ that drops to 0 rows is a regression.

### 1.2 Where does a thing live? (the most important modeling decision)

| The thing is... | Model it as | Example |
| --- | --- | --- |
| a topic you write about (has a description) | an **O or N** with its own frame | `ml/rmse` (N "RMSE: Root Mean Squared Error") |
| a real-world entity referenced from many places, no own text | a **free entity** in a `.cave` (foreign frame) | `person/marketa` |
| a line of a list you keep (gift idea, book to read) | a **list item** - derived entity, nothing to write | `gift/kasmir-svetrik` |
| a value you filter or sort by | an **attribute** | `status: done`, `direction: lower-is-better` |
| a kind you want inheritance / templates / instance lists for | a **class** (`IS`) | `gift`, `theatre EXTENDS experience` |
| a link between two things | a **relationship** (verb) | `GIFT-FOR person/marketa`, `USED-FOR ml/regression-problems` |
| an informal label | a **tag** (already a generated fact, `HAS tag: ...`) | `#important` |

Rules of thumb:

* **IS vs attribute**: use `IS` when you want subclasses or templates (`?g IS experience` also finds theatre);
  use an attribute for a flat value. Don't do both for the same dimension.
* **Don't promote list items to Notes.** 365 gifts as Notes would destroy the Notebook; as derived entities they
  cost nothing and are fully queryable.
* **Don't re-model what is free**: structure (`IN`, `CHILD-OF`), tags, dates, links, domains are generated facts.
* **Name a structure instead of tagging its members**: one anchor (`children-are`) on a parent N classifies all
  its descendants - now and in the future.

### 1.3 Identifiers

* Readable, namespaced, stable, **at most 2 segments**: `person/marketa`, `gift/kasmir-svetrik`, `ml/rmse`.
* **No meaning in the path** (v0.1 used `gift/marketa/26-xmas/...`: 4 segments, and it lies when an idea moves to
  another person). Recipient, occasion and year are claims.
* List item ID = `<item-class>/<slug of the label>` (+ `--<Crockford hash>` on a collision). It is derived, so it
  changes when the label is edited; claims the human attached to the old ID stay in the `.cave` as a foreign frame
  (nothing is lost) and are re-attached by renaming the subject - an accepted trade-off for zero bookkeeping (MD14).
* Classes are `cls/<name>` in `.cave` files; typing the plain name after `IS` is enough (SM_DESIGN.md §19).
* N frames may choose their own short ID; the N is matched by `mf/id` (and `mf/name` as a fallback).

### 1.4 Vocabulary hygiene

* **Reuse before inventing**: builtin verbs (`USES`, `MENTIONS`, `OWNS`, `REPLACES`, `ALIAS`, `EXCLUDES`, ...) first.
* **Every new verb gets a reverse** in the Ontology (`GIFT-FOR` / `RECEIVES`), otherwise reverse queries are silent.
* **Enums for closed sets** (`direction: lower-is-better|higher-is-better`): completer, fill-in hints, consistent
  queries - and the only kind of attribute Wingman suggests (§7).
* **Describe every class and attribute in one line in its Ontology Note.** *The description is the prompt*:
  measured on 30 ML Notes, the same 2B model was right in **40 %** of cases without the description of `direction`
  and in **80 %** with one generic sentence (§5.3). It is also what the human reads (tooltips, View > Ontology).
  Describe enum values as `- value: description` lines - Wingman gets them too.
* **Give the terms a look** (`label`, `color`, `icon`, `reverse-label`): a class icon marks its instances everywhere;
  `object-class` of a verb makes completion offer fitting objects first (SM_DESIGN.md §17).
* **Values**: ISO dates, **recurring dates as `--MM-DD`** (`06-21` parses as a number w/ unit), numbers with units,
  lowercase-dash enum values.
* **Store the subject-side verb on the frame that owns the knowledge** (`gift GIFT-FOR person`).

### 1.5 Entity resolution

One real-world thing = one ID; surface forms are aliases on the canonical entity:

```cave
person/marketa IS cls/person
person/marketa HAS
  name: Marketa
  alias: Marketka
  alias: Markéta
  relation: wife
  birthday: --03-14
  name-day: --07-13
```

Queries resolve aliases in constants (built): `?g GIFT-FOR Marketka` = `?g GIFT-FOR person/marketa`.
Merging two entities is `a ALIAS b`; keeping them apart is `a ALIAS NOT b` - ordinary human claims.

### 1.6 Claim lifecycle (built)

| State | Written as (by the writer) | Fact? | Who |
| --- | --- | --- | --- |
| rule output | nothing - derived on the fly | yes | MindForger (L0/L1) |
| suggestion | `ml/mae HAS direction: lower-is-better @src:qwen3.5-2b #suggested` | **no** (only *Include suggested*) | Wingman |
| accepted | `ml/mae HAS direction: lower-is-better @src:qwen3.5-2b` | yes | human: Accept drops `#suggested` (+ confidence) |
| rejected | `ml/mae HAS NOT direction: higher-is-better @src:qwen3.5-2b` | no (negation) | human: Reject; blocks re-suggestion |
| human | `person/karel HAS relation: son` | yes | human |

* `#suggested` is the CAVE book's tag for machine suggestions.
* **Rejection is negation** ("this is false"), matched on (subject, verb, key, value) regardless of `@src`, so another
  model never re-suggests it; a negation also beats a rule (`gift/x IS NOT book` overrides the keyword match).
* A suggestion never satisfies a class template: `mf/missing` stays until the value is accepted.
* No confidence is written: a local model's self-reported number is not a probability (MD16).

### 1.7 Source sync

The Gifts Notebook has 4,794 revisions. v0.2 proposed persisting rule output as an engine-owned series with a
reconciler. v0.3 is simpler and stronger: **rule output is never persisted** - list items, anchors, header grammar
and link facts are derived when they are needed (like `IN` or `LINKS-TO`), so a ticked checkbox is `status: done`
in the next query, without a save hook, a reconciler or `.cave` churn. Only the cost of computing them matters
(§11.4: all facts of 24.5k Notes in ~0.8 s, built lazily on the first query after a save).

---

## 2. Case study A: `memory/family/INCOMMING-gifts.md`

### 2.1 Source analysis (L0, measured)

| Metric | Value |
| --- | --- |
| Size | 2,811 lines, 26 Notes, created 2017, revision 4,794 (the most *used* Notebook) |
| People | N titles carry name + birthday + name day: `😺 Marketa 14/3 13/7`, `Karel 8/2 4/11`, ... |
| Occasions | free-text headers, CZ/EN mixed: `Vanoce '26`, `Svátek '25:`, `Narozky '25:`, `Birthday 2017:` |
| Item notation | evolved over 10 years: `* [x]` given / `* [ ]` idea / `* [w]` planned (263 / 102 / 16); legacy `o`/`x`; `* idea` / `- done` |
| Section modifiers | `Backlog:`, `Fallbacks:`, `Extras:`, `Skip:`, `Napříště:`, `WIP/tough:`, `$ by Markéta` (payer!) |
| Links | 428 web links (alza 15, etsy 12, tchibo 9, ...), 1 attachment image, 0 MindForger links |
| Duplicates | old N `Dary` repeats people under other names: `Mamka` = `Mama`, `Karlík` = `Karel`, `Tobi` |

### 2.2 The model as the human writes it (all of it)

```cave
; family/INCOMMING-gifts.cave - human decisions only
incomming-gifts HAS
  extract: list-items          ; opt-in: checkbox items of this Notebook are entities
  item-class: gift
incomming-gifts/marketa HAS children-claim: "GIFT-FOR person/marketa"   ; anchor: items of this N are for her
person/marketa HAS alias: Marketka                                      ; + the people (§1.5)

; ontology.cave - the dictionary on the class definitions
ontology/book HAS keywords: "kniha, knihy, knizka, book, books, kosmas"
ontology/theatre EXTENDS cls/experience
```

Classes, verbs and attributes of the domain: `person`, `gift`, `gift-list`; 26 categories in a small taxonomy
(`book, music, film EXTENDS media`, `theatre, concert, trip, restaurant, tickets, course EXTENDS experience`, ...);
`GIFT-FOR / RECEIVES`, `GIVEN-BY / GAVE`, `ABOUT / SUBJECT-OF`.

### 2.3 Results

| | Prototype (v0.1, Python) | MindForger engine (v0.3, C++) - measured |
| --- | --- | --- |
| items | 529 (checkboxes + `[w]` + legacy `o`/`x` + section modifiers) | **365** (`[ ]` / `[x]` checkboxes - generic rule only) |
| status | given 310 / idea 201 / planned 17 / skipped 1 | **done 179 / todo 69** for Marketa (CQ1: 248 items) |
| categorised by keywords | 251 = 47 % | **172 = 47 %** (incl. sub items inheriting the parent's category) |
| categorised by LLM | 247 by Claude (upper bound) | small local models: ≤ 33 % agreement - not used by default (§5) |
| recipient | regex on N titles + alias table | anchor `children-claim` on 11 person Notes (11 human decisions) |
| occasion, year | CZ/EN header dictionary | not extracted (gift-specific, YAGNI for the generic engine) |

The engine finds fewer items on purpose: it only implements the generic checkbox grammar. The legacy notations
(377 lines) are a one-off job for structure extraction (P4, T2+), the `[w]` state and the occasion headers are
user-specific conventions which don't justify engine features yet.

### 2.4 Queries (measured C++ on `mf-dev-2026`)

```cave
?g GIFT-FOR person/marketa, ?g HAS status: ?s       ; 248 rows, 29 ms - Group by ?s: done 179, todo 69
?g GIFT-FOR Marketka, ?g HAS status: done           ; 179 rows - the alias resolves
?g IS book, ?g GIFT-FOR ?p                          ; 55 rows - Group by ?p: person/marketa 53, person/mama 2
?g IS gift, ?g IS ?c                                ; Group by ?c: book 57, clothing 23, t-shirt 14, food 13,
                                                    ;   music 13, hardware 11, theatre 10, flowers 9, voucher 7, ...
```

(The demo data uses the original person IDs; this document shows them anonymized.) Prototype-era queries over the
richer v0.1 data (occasions, years, payer) are kept in the v0.2 document (`scratchpad/SM_ONTO_MODELING.v02-anon.md`);
they need gift-specific rules the engine doesn't have.

### 2.5 Lessons

* The *conventions in the user's head* are the model: checkboxes, "this Note is about Marketa", keywords.
  Written down once, they work forever - on any machine.
* Generic rules beat clever ones: the generic checkbox + keyword rules reproduced the prototype's 47 % coverage
  with ~200 lines of C++ instead of a gift-specific parser.
* Personal shorthand (`termoska`, `cokoladovna Janek`, `Jaromir 99`) defeats small models in Czech *and* English
  (§5.3) - the human's keyword corrections are the scalable path.

---

## 3. Case study B: `memory/ai/ML.md`

### 3.1 Source analysis (L0, measured)

| Metric | Value |
| --- | --- |
| Size | 7,483 lines, **486 Notes** up to depth 8, 48 attachment files |
| Links (C++ link classifier) | 216 (Note, domain) facts over 86 domains (YouTube 53, Wikipedia 27+4 cs, GitHub 8, arXiv 6); 15 broken links: stale TOC anchors, absolute paths into another copy of the repository, missing images |
| Header grammar | `ABBR: Expansion \| alias` (56 valid abbreviations after the acronym validator), `[category] name`, shortcuts `>>>` / `^^^` = "described elsewhere" |
| Duplicates | RMSE in 3 places, Accuracy / Precision / Recall / F1 twice |

### 3.2 Competency questions

| # | Question |
| --- | --- |
| CQ6 | Which **objective metrics** are used with **regression**? (and lower or higher is better?) |
| CQ7 | Which objective functions miss the `direction`? (what to complete) |
| CQ8 | Which encoder (BERT-like) models do I know? |
| CQ9 | Where is R2 / RMSE described - and which Notes are just shortcuts to it? |
| CQ10 | Which Notes link to other Notebooks? Which have broken links? |

### 3.3 The model as the human writes it

```cave
; ai/ML.cave - human decisions only
ml HAS extract: headers                                          ; opt-in: header grammar of this Notebook
ml/scorers-regression HAS
  children-are: objective-metric                                 ; anchor (19 such parent Notes)
  children-claim: "USED-FOR ml/regression-problems"
ml/scorers-regression EXCLUDES ml/root-square-mean               ; 14 exclusions (grouping Notes, false positives)
ml/encoder HAS children-claim: "architecture: encoder"

; ontology: cls/objective-metric EXTENDS cls/objective-function; cls/objective-function EXPECTS USED-FOR, direction
; direction: enum lower-is-better | higher-is-better, w/ a one-line description (§1.4)
```

### 3.4 Results (measured C++) vs. prototype

| | Prototype (v0.1) | Engine (v0.3) |
| --- | --- | --- |
| CQ6 `?m IS objective-metric, ?m USED-FOR ml/regression-problems` | 7 | **7** |
| CQ7 `?x IS objective-function, ?x HAS mf/missing: ?what` | 31 | **31** (Group by: direction 30, USED-FOR 1) |
| CQ8 encoders | 5 | **5** |
| abbreviations (header grammar + validator) | 53 | **56** |
| `>>>` shortcuts resolved to `ALIAS` | 9 (11 unresolved) | **14** (incl. across Notebooks by exact name) |
| what the human wrote | anchors + exclusions + tables in Python | 19 anchors + 14 exclusions in `ML.cave` |

### 3.5 Lessons

* **Anchors are the highest-value human action**: 19 decisions -> all metrics, losses, algorithms and language models.
* **Real data corrected the design**: v0.2 said "EXCLUDES stops the anchors for the N *and its subtree*". The
  human excluded grouping Notes (`Root / Square / Mean`) whose *children* are metrics - with subtree semantics CQ6
  dropped from 7 to 2 rows. `EXCLUDES` now applies to the named N only.
* **Shortcuts are aliases, not instances**: `Recall >>>` under an `[eval]` anchor first became an evaluation metric
  of its own - CQ7 counted it as incomplete and Wingman was asked for its `direction`. Anchors now skip Shortcut Notes
  (when the Notebook uses the header grammar); CQ7 went from 33 to the prototype's 31.
* Markdown links are URL encoded (`Screenshot%20from...png`) - the first link classifier reported 56 broken links in
  `ML.md`; after percent-decoding the paths 15 remain (stale TOC anchors, absolute paths into another copy).

---

## 4. What MindForger does itself (L0 + L1) - built

No AI, no new dependency, deterministic, derived on the fly.

| Rule | Opt-in | Derived facts | Notes |
| --- | --- | --- | --- |
| **link classifier** | always | `mf/domain` (per web link), `mf/attachment` (existing local file), `mf/broken-link` (missing file, `.md` or `#anchor`) | same scan as `LINKS-TO`; memory-root relative links (`ai/ai.md` from `ai/`) resolved as a fallback (G6); paths percent-decoded |
| **header grammar** | O: `extract: headers` | `abbreviation`, `expansion`, `alias`; `X >>>` / `X ^^^` -> `ALIAS <canonical N>` | acronym validator: uppercase letters of the abbreviation are a subsequence of word initials; canonical N by abbreviation, alias or name in the O, then by exact name in the repository |
| **anchors** | parent N: `children-are`, `children-claim`, `EXCLUDES` | `IS <class>` (nearest anchor wins), claims (accumulate), shown as *Generated* rows w/ comment `anchor: <parent>` | `children-claim` uses the quick-add syntax (`VERB object` or `key: value`); `EXCLUDES` affects the named N only; Shortcut Ns (`X >>>`, w/ header grammar) are skipped; the N's own negation beats the anchor; anchored classes drive templates (`mf/missing`) |
| **list items** | O: `extract: list-items`, `item-class: <class>` | entity `<class>/<slug>`: `IS <class>`, `name`, `status: todo\|done`, `mf/domain`, category, anchor claims of the owning N; the N `MENTIONS` it | `- [ ]` / `- [x]` (`*`, `+` too), code blocks skipped, continuation-line URLs, sub items inherit the parent's category; human claims on an item live in a foreign frame and negations beat rules |
| **keyword dictionary** | class definition: `keywords: "a, b"` | category `IS <class>` of list items | `prefix:` first, then whole words, then multi-word keywords; lowercase |
| **aliases in queries** | `alias:` attributes | constants resolve to the canonical entity | G3 |

Not built (YAGNI until a case needs it): Link Doctor repairs (the `mf/broken-link` query is the list), occasion /
year headers, `[w]`-like custom checkbox states, shortcut resolution by similarity.

---

## 5. Automation tiers: CPU-only, GPU, cloud

### 5.1 Tiers

| Tier | Machine | What runs | Status |
| --- | --- | --- | --- |
| **T0** | any, no models | L0 + L1 + human (§4) - the complete product | built |
| **T1** | CPU only (measured: i7-8550U, 4C/8T, 31 GB) | Ollama w/ 2-4B instruct models: closed-set suggestions | built, measured §5.3 |
| **T2** | GPU 8-16 GB VRAM / Apple Silicon 16-32 GB | same features interactive (estimate: 10-30x faster), 7-9B models | not measured (no GPU here) |
| **T3** | ≥ 24 GB VRAM / ≥ 64 GB unified | 14-32B: ontology bootstrap, legacy structure, NL query agent | planned |
| **TC** | cloud (OpenAI, OpenRouter) - **optional** | any feature, structured outputs supported | built; confirmed once per session before Note text is sent |

MindForger is privacy first (<https://www.mindforger.com>: "Your Notes live locally on your machine", "uploads
nothing"). Semantic suggestions follow it: local Ollama is the recommended provider, a cloud provider works only
after the user confirms that the titles and text of the Notes will be sent to it.

### 5.2 Task × tier

| Task | T0 | T1 (CPU, measured) | T2/T3 (GPU) | TC |
| --- | --- | --- | --- | --- |
| links, header grammar, anchors, list items, dictionaries | ✅ built | same | same | - |
| suggest missing enum values of a Note (*Suggest Missing Values*) | fill-in rows | ✅ ~12-30 s/Note, 77-87 % right w/ described options | interactive (estimate) | ✅ |
| classify list items into categories (*Classify List Items*) | keywords | ⚠️ 2-4 s/item, ≤ 33 % agreement - offered, reviewed | to be measured | ✅ (best quality, estimate) |
| NER, legacy structure (P4), ontology bootstrap (P1), NL -> CAVE-Q agent (P5) | - | not recommended | planned | planned |

### 5.3 Measurements (T1, this machine)

**Embeddings** (Ollama `/api/embed`, batches of 32, 529 gift labels):

| Model | Speed | kNN over 251 rule-labelled items, 247 hard items vs. Claude's labels | Zero-shot vs. class descriptions |
| --- | --- | --- | --- |
| `embeddinggemma` (300M) | 54 ms / label | 17 % leaf, 22 % top-level agreement | 16 % |
| `qwen3-embedding:0.6b` | 157 ms / label | 17 % / 20 % | 28 % (w/ instruction prefix) |

Leave-one-out on the *easy* (rule-labelled) items reaches 93-97 % at high confidence, but with 37-45 % coverage -
the embeddings re-learn the keywords, they don't generalize to the hard items. **Verdict: no embeddings for
classification** (the v0.2 "kNN workhorse" is dropped); possible use for duplicate/link candidates is unmeasured.

**LLM classification of list items** (`/api/chat`, JSON-schema `enum` of 26 classes + `unknown`, 25 labels per
request, few-shot examples from rule-labelled items, 100 hard items + 31 non-gifts):

| Model | Labels | Time | Answered | Agreement w/ Claude (top-level) | Non-gifts abstained |
| --- | --- | --- | --- | --- | --- |
| qwen3.5:2b | Czech | 1.6 s / item | 10 % | 30 % | 30 / 31 |
| qwen3.5:4b | Czech | 2.8 s / item | 81 % | 33 % | 21 / 31 |
| qwen3.5:2b | English (Claude's translation, no few-shot) | ~1.6 s / item | 17 % | 24 % | - |
| qwen3.5:4b | English (Claude's translation, no few-shot) | 3.9 s / item | 74 % | 31 % | - |

The language is not the problem - the terse personal shorthand is (and some labels are genuinely ambiguous:
"chocolate shop" is food or restaurant). The feature is offered as reviewed suggestions; keywords stay the
reliable path.

**LLM completion of a missing attribute** (`direction` of 30 English ML Notes; reference = textbook answers, 4 of
them not-applicable, which the Ontology's two-value enum can't express):

| Path | Model | Options described | Correct | Time |
| --- | --- | --- | --- | --- |
| Python benchmark | qwen3.5:2b | yes (in the prompt) | **23 / 30 = 77 %** | 13.8 s / Note |
| Python benchmark | qwen3.5:4b | yes | **26 / 30 = 87 %** | 29.7 s / Note (under build load) |
| **MindForger** (*Suggest Missing Values*) | qwen3.5:2b | **no** (Ontology Note w/o description) | **12 / 30 = 40 %** | 12.0 s / Note |
| **MindForger** (*Suggest Missing Values*) | qwen3.5:2b | **yes** (one generic sentence in the Ontology Note) | **24 / 30 = 80 %** (24 / 26 = 92 % of the expressible ones) | 14.7 s / Note |

**Throughput** (CPU): 2B - prompt 23-87 tok/s (the shared prefix is cached after the first request), output
7.7-8 tok/s; 4B - prompt 14-32 tok/s, output 3.8-5 tok/s. **Output format matters on a CPU**: a compact array of
class names instead of `[{"i":0,"class":"book"}, ...]` cut the output from 578 to 137 tokens per 25 labels and the
batch time from 114 s to 69 s.

**Decision models** (`tev1`, `tev1:0.8b`, Ollama `/v1/systemone`): every request, including the example of the
author's Note, failed with HTTP 400 `Value looks like object, but can't find closing '}' symbol` in < 1 ms - the
endpoint is not usable on Ollama 0.40.25 here. MindForger therefore asks ordinary instruct models with a JSON
schema `enum` - works with every provider.

### 5.4 Design consequences (built)

* Suggestions only for **closed sets** (enum attributes, categories) - small models pick well, write badly.
* Prompts carry the **Ontology descriptions** of the attribute / categories; few-shot examples for categories
  come from the items the rules already categorised (the user's own data).
* **Compact structured output** (one enum value per item, `minItems` = `maxItems`), temperature 0, no thinking.
* Everything is reviewed: no auto-accept (no calibrated confidence exists - §8).
* Long runs: one request per Note / 25 items, the UI stays responsive (worker thread, busy cursor, progress in
  the status bar).

---

## 6. Small local models (L2) - findings

| Family | Finding | Decision |
| --- | --- | --- |
| decision models (Jev-style `tev1`, `/v1/systemone`) | endpoint fails on Ollama 0.40.25 (§5.3); local `tev1` takes 2-26 options and 2k context | not used; the `enum` JSON schema on instruct models covers the same "pick one" shape |
| embeddings (`embeddinggemma`, `qwen3-embedding`) | do not classify personal shorthand (≤ 28 %) | not used for classification; candidates for duplicate detection later (unmeasured) |
| NER (GLiNER, XLM-R, RobeCzech) | not measured | I4, only on a measured gap; first a gazetteer from the alias table (T0) |

---

## 7. Wingman LLM (L3)

### 7.1 Engine (built)

* `CommandWingmanChat` has an optional `system` prompt and `formatSchema` (JSON schema). Ollama sends them as
  `system`, `format`, `think: false`, `temperature: 0`; OpenAI and OpenRouter as a system message and
  `response_format: json_schema` - one shared request builder (`OpenAiWingman::chatRequest`).
* `SemanticSuggester` (lib) builds the request and **validates** the answer against the vocabulary (unknown keys,
  values or categories are dropped), writes `#suggested` claims with `@src:<model>`. Pure functions - unit tested
  with canned answers; the app runs Wingman in a worker thread.

### 7.2 P2 - Suggest Missing Values (built: Note > Wingman LLM > Suggest Missing Values)

For each attribute the class template of the Note expects (incl. classes from anchors) which is missing and has a
closed set of values: schema `{"<key>": {"enum": [values..., "unknown"]}}`; prompt = title, path of parent Notes,
classes, the first 1,500 characters of the description, and per key its Ontology description and allowed values.
`unknown` and invalid values are dropped. The suggestions appear as dimmed italic rows in the Attributes tab and in
*View > Ontology > Suggestions*.

### 7.3 P3 - Classify List Items (built: Notebook > Wingman LLM > Classify List Items)

Items of a Notebook with `extract: list-items` that no keyword categorised and no suggestion or decision covers;
categories = classes with `keywords` (the user's dictionary) + their descriptions; few-shot = one rule-categorised
item per category from the same Notebook; 25 items per request, answer = array of categories in order. The Review
dialog opens with the results.

### 7.4 Planned (T2/T3/TC)

| Prompt | Purpose | Notes |
| --- | --- | --- |
| P1 ontology bootstrap | classes, verbs, attributes, CQs for a Notebook | output to an Ontology diff; CQ queries executed before approval |
| P4 structure extraction | legacy free-text lists | deterministic post-check: every label must occur in the source chunk |
| P5 NL -> CAVE-Q agent | Recall > Ask Wingman | tools: vocabulary, resolve, query, `groupCounts` (built in the lib), read; T1 = template mode (pick a saved query + fill constants) |
| P6 answer from rows | phrase results | counts from `groupCounts`, never computed by the LLM |

---

## 8. Quality: gold sets and calibration (planned, I2)

Not built: there is no calibrated confidence yet, therefore suggestions carry none and nothing is auto-accepted.
Plan: a stratified sample (≈ 100 items / 50 Notes) labelled by the human in the Review dialog ("gold mode"),
precision / coverage per extractor and model, a reliability table (raw score -> observed precision); auto-accept
only above a threshold the user chooses with that evidence. The §5.3 measurements used a textbook reference (ML)
and Claude's labels (gifts) as stand-ins.

---

## 9. The human: decisions and review (built)

| # | Decision | Stored as | Case A | Case B |
| --- | --- | --- | --- | --- |
| H1 | the model (classes, verbs, attributes + descriptions) | Ontology Notes | 26 categories, 3 verbs | 7 classes, 2 attributes |
| H2 | entity resolution | `alias`, `ALIAS`, `ALIAS NOT` | 8 people | - |
| H3 | anchors + exclusions + opt-ins | `children-are`, `children-claim`, `EXCLUDES`, `extract` | 11 person anchors | 19 anchors, 14 exclusions |
| H4 | dictionary | `keywords` on classes | 15 classes | - |
| H5 | review suggestions | accept / reject (negation) | as needed | ~30 `direction` values |

**Suggestions** (*View > Ontology*): all `#suggested` claims of the repository - thing, claim, source, Notebook;
sort by the claim column to decide a group, multi-select, *Accept* (A), *Reject* (R), *Accept All*, double click
opens the Note. **Claims panel**: suggestions are dimmed italic rows with the tooltip "not a fact until accepted";
in the editor the context menu offers *Accept Suggestion* / *Reject Suggestion* (rejected rows are struck out).
***Recall by Semantics***: *Include suggested* checkbox, *Group by...* (counts per value of a column).
Safety: Review is modal and refused while an editor is open, and Wingman results are discarded if an editor was
opened during the run - an editor's save would otherwise overwrite the decisions with its stale copy.

---

## 10. UX: menus (built)

| Menu | Action |
| --- | --- |
| Note | *Semantics > Classify Children As...* (anchor: pick or type a class) |
| Note > Wingman LLM | *Suggest Missing Values* |
| Notebook > Wingman LLM | *Suggest Missing Values* (every incomplete N, progress + Stop, then Review) · *Classify List Items* |
| Recall | *Recall by Semantics* (Ctrl+Shift+Q, w/ *Include suggested* + *Group by*) |
| View | *Ontology* (Ctrl+Shift+G) w/ tabs Terms, Ontology Notebook, References, Suggestions (v1.7) |
| Notebook | *Make Ontology* (v1.7) |
| Notebook / Note Attributes tab | `extract`, `item-class`, `children-are`, `children-claim`, `keywords` are builtin keys (completer, documented) |

Dialogs and messages say what is missing (no categories -> "give classes keywords", no list items -> "the Notebook
needs extract: list-items").

---

## 11. Architecture (as built)

### 11.1 Library

```
lib/src/model/semantic_frame.h                 CaveClaim: isSuggested(), accept(), reject(), isSameStatement();
                                               SemanticFrame::rejects()
lib/src/mind/semantics/semantic_rules.h/.cpp   L1 pure functions: acronym validator, header grammar, web domains,
                                               checkbox list items, keyword categorization
lib/src/mind/semantics/semantics.h/.cpp        facade: link classifier in the link scan, anchors, header rows,
                                               list items (getItems), suggestions (getSuggestions, suggest),
                                               aliases (canonical), keywords, include-suggested fact base
lib/src/mind/semantics/semantic_query.h/.cpp   alias-aware constants, groupCounts
lib/src/mind/semantics/semantic_suggester.h/.cpp  Wingman requests (prompt + JSON schema) and answer validation
lib/src/mind/semantics/semantic_vocabulary.*   builtin: EXCLUDES/EXCLUDED-BY, children-are, children-claim, extract
                                               (enum), item-class, keywords, alias, expansion, name, status (enum),
                                               mf/domain, mf/attachment, mf/broken-link; splitList() shared
lib/src/mind/ai/llm/wingman.h, ollama_*, openai_*, openrouter_*   system prompt + structured output
```

### 11.2 Application

```
app/src/qt/semantics/ontology_suggestions_tab.*    Suggestions
app/src/qt/semantics/claims_panel.*                 suggestion rows, Accept/Reject in the editor
app/src/qt/semantics/semantic_query_dialog.*        Include suggested, Group by
app/src/qt/main_window_presenter.*, main_menu_*     actions, worker-thread Wingman runs, cloud confirmation
app/src/qt/semantics/ontology_dialog.*, term_look.*  v1.3: Ontology overview, the look of terms (SM_DESIGN.md §17)
```

### 11.3 Tests

`lib/test/src/semantics/cave_test.cpp` - 23 tests (8 new): header grammar + validator, list items + keywords,
suggestion lifecycle (not a fact, accept, reject blocks any source, persisted form, reload), anchors (nearest wins,
EXCLUDES, shortcuts skipped, own negation, templates, not persisted), link classifier (domains, attachments, percent-decoding,
broken links, memory-root links), list items w/ aliases, rejections and `groupCounts`, suggester requests and
answer validation (invalid / unknown values dropped, compact classification schema, few-shot). The whole lib suite
(217 tests) passes. v1.3 added the Ontology tests (25 CAVE tests, 219 in the suite).

### 11.4 Performance (measured C++, 640 Notebooks / 24.5k Notes, idle machine)

| | v1.1 | v0.3 |
| --- | --- | --- |
| index (IDs, vocabulary, incoming, link scan incl. link classifier, rule indexes) | 140 ms | **240 ms** (link classifier scans 805k description lines: ~60 ms) |
| all facts on the first query after a save | ~600 ms (319k) | **~0.8 s** (345k: + domains, attachments, broken links, anchors, 365 list items) |
| view of a Note (generated rows) | - | 0.1-2.6 ms (derived items and header grammar cached per index refresh) |
| queries | 5-120 ms | 6-68 ms |

---

## 12. Engine gaps (status)

| # | Gap | Status |
| --- | --- | --- |
| G0 | a new verb gets no reverse | open - ask for the reverse in the editor (generated definitions hint at `reverse`, v1.3) |
| G1 | `06-21` parses as a number | documented: use `--MM-DD` |
| G2 | templates / `mf/missing` for free entities | open |
| G3 | aliases in queries | **done** (`alias:` attributes); `ALIAS` closure open |
| G4 | free entities have no editor | open (*View > Ontology > Suggestions* covers suggestions of free entities) |
| G5 / G8 | suggestions were facts | **done** |
| G6 | memory-root relative links | **done** |
| G7 | home of shared entities | convention: a People Notebook whose O CAVE ID is `person` |
| G9 | builtin vocabulary for rules | **done** |
| G10 | rule output goes stale | **done** - derived on the fly (MD14) |
| G11 | many foreign frames in one O | no longer applies - items are derived |
| W1 / W2 | system prompt, structured output | **done** (Ollama, OpenAI, OpenRouter) |
| W3 | batch embeddings | dropped (no use case, §5.3) |
| W4 / W5 | tool calling, capability detection | open (I3), cancel is done |

---

## 13. Plan

| It. | Scope | Status |
| --- | --- | --- |
| **I1 - T0** | suggestion lifecycle, link classifier, header grammar, anchors, list items, dictionaries, aliases, group counts, Review dialog, Classify Children As | **done** |
| **I2 - T1** | Wingman structured output; Suggest Missing Values (Note and whole Notebook); Classify List Items; CPU measurements | **done**; open: gold mode + calibration (§8), *Suggest* button in the Attributes tab |
| I3 - T2/TC | P1 bootstrap, P4 structure, P5 agent (W4 tools), measurements on a GPU | planned |
| I4 | NER | only on a measured gap |

---

## 14. Artifacts

* Demo data on `~/mf-dev-2026` migrated to the v0.3 conventions by `scratchpad/onto2/migrate.py`: `ai/ML.cave`
  (anchors, exclusions, `extract: headers`), `family/INCOMMING-gifts.cave` (opt-in, person anchors, people),
  `ontology.cave` (keywords on 15 classes), `ontology.md` (description of `direction`). `ai/ML.cave` also holds the
  37 `direction` suggestions of the second end-to-end run (qwen3.5:2b) - open *View > Ontology > Suggestions* to try
  the review. Backups of the v0.1 files: `scratchpad/onto2/backup/`.
* Benchmarks (Python): `scratchpad/bench/` - `knn.py`, `zeroshot.py`, `llm_cls.py`, `ml_dir.py`, `score_e2e.py`,
  logs and outputs; English translations of the 100 sampled labels: `en_labels.txt`.
* Harness (C++/Qt, offscreen): `scratchpad/harness/` - `bench`, `query`, `suggest`, `ui` (screenshots in `out/`).
* Ollama 0.40.25 runs from `~/.local/opt/ollama-0.40.25` on port 11435 with models in `~/.local/share/ollama-models`
  (the system Ollama 0.24 on 11434 is untouched).
* scratchpad = `/tmp/claude-1000/s/366853302848/scratchpad` (may be cleared).

---

## 15. Decisions and open questions

| # | Decision | Rationale |
| --- | --- | --- |
| MD1 | IDs ≤ 2 segments, no meaning in the path | CAVE, D2 consistency |
| MD2 | anchors are derived facts | DRY, moving a Note re-classifies it |
| MD3 | anchors: `children-are` (nearest wins) + `children-claim` (quick-add syntax, accumulate) | general, no new syntax |
| MD3b | `EXCLUDES` applies to the named N only; Shortcut Ns are not anchored | real data (§3.5) |
| MD4 | list items: generic checkbox grammar only | 47 % coverage w/o gift-specific code |
| MD6 | NER only on a measured gap | no new dependency |
| MD7 | no evidence context on claims | contexts are part of CAVE claim identity |
| MD9 | shared entities: People Notebook w/ O CAVE ID `person` | `person/marketa` is the N |
| MD10 | prototype not committed (personal data) | tests use synthetic fixtures |
| MD12 | `#suggested` | CAVE convention |
| MD13 | rejection = negation, any source | "this is false" |
| **MD14** | **rule output is derived on the fly, never persisted** (replaces v0.2's engine series + reconciler) | KISS, never stale, no churn; trade-off §1.3 |
| MD15 | aggregation by MindForger (`groupCounts`, *Group by*) | LLMs miscount |
| MD16 | no confidence, no auto-accept until calibrated | self-reported confidence is not a probability |
| MD17 | default tier T0; local Ollama recommended; cloud optional + confirmed | privacy first |
| MD18 | Wingman suggests only closed sets, w/ Ontology descriptions in the prompt | §5.3 |
| MD19 | no embeddings, no decision models in the product for now | measured §5.3 |
| Q1 | CPU-only measurement | **done** (§5.3) |
| Q2 | anonymize the document | **done** |
| Q3 | cloud allowed? | **yes, optional** - confirmation dialog once per session (MD17) |
| Q4 | re-extraction on save? | **moot** - rule output is derived on the fly (MD14): always current, nothing to save |

Open (author) - also tracked, with the pending work and the vision, in the backlog of `README.md`:

| # | Question | Recommendation |
| --- | --- | --- |
| ❓ O1 | Should list items support custom checkbox states (`[w]` planned) and status names (given/idea instead of done/todo)? | only if a second Notebook needs it; then a `status-<char>: <value>` key on the O frame |
| ❓ O2 | Re-attach human claims when a list item label is edited? | wait for real cases; the orphaned frame is visible in the `.cave` and in Review |
| ❓ O3 | Persist saved queries (CQs) in the repository (I43)? | yes - they are the regression tests of the semantic memory |

---

## Appendix A: changes

**v0.4 (2026-12-22)**: "semantic memory" naming; Ontology as documentation (labels, colors, icons, descriptions in
the definition N text, enum value descriptions in Wingman prompts, `View > Ontology`, SM_DESIGN.md §17);
anchors are first-class (instances, incoming rows, editor templates); Notebook-level *Suggest Missing Values*; open
items consolidated in the backlog of `README.md`.

**v0.3 (implementation + CPU measurements)**: built I1 and the T1 part of I2 (§11); measured embeddings, LLM
classification and attribute completion on a CPU (§5.3) - dropped the kNN/embeddings plan and decision models,
constrained Wingman to closed sets with Ontology descriptions; rule output derived instead of persisted (MD14);
`EXCLUDES` semantics corrected by real data; anonymized.

**v0.2 (review of v0.1)**: stale materialized claims (critical); suggestions counted as facts (critical); missing
CPU/GPU tiers (critical); unmeasured precision presented as measured; `tev1` option limit; uncalibrated
confidence; LLM counting; 4-segment IDs; `@line:` evidence; `@ 0%` instead of negation; `#proposed` vs
`#suggested`; missing Wingman engine work; ignored existing CPU tooling; no tests/architecture/acceptance criteria.
