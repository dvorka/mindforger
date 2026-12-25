# Semantic Memory: Step-by-Step Guide (ML Notebook)

This guide takes the **ML: Machine Learning** Notebook (`memory/ai/ML.md`) from no semantics to a semantic memory you can query and
navigate. The Notebook has about 7,500 lines and 486 Notes, many of them metrics, losses, algorithms and models scattered across
the tree. The same steps work for any larger Notebook.

**Effort:** about 1 hour of decisions (roughly 35 clicks plus 3 Ontology Notes). Optionally add a local LLM run to fill in values.

**End state:**

| You ask | Query (Recall > Recall by Semantics, `Ctrl+Shift+Q`) | Rows |
| --- | --- | --- |
| Which metrics do I use for regression? | `?m IS objective-metric, ?m USED-FOR ml/regression-problems` | 7 |
| Which metrics and losses should I minimize? | `?m IS objective-function, ?m HAS direction: lower-is-better` | 1 → more as you fill in |
| Which Notes are incomplete, and what is missing? | `?x IS objective-function, ?x HAS mf/missing: ?what` + *Group by* `?what` | 31 → 0 |
| Which encoder (BERT-like) models do I know? | `?m IS language-model, ?m HAS architecture: encoder` | 5 |
| What does an abbreviation mean? | `?x HAS abbreviation: GGUF` | |
| Which links are broken? Which arXiv papers do I cite? | `?x IN ml, ?x HAS mf/broken-link: ?l` · `?x IN ml, ?x HAS mf/domain: arxiv.org` | 15 · 6 |

The row counts were measured on the demo repository (`ml` is the ID of the Notebook; without `?x IN ml` a query searches the whole repository). Navigation becomes semantic too: the Note *Regression problems* lists every
metric and loss used for it, the class *loss-function* lists all its instances, and a double click on `direction: lower-is-better`
finds every other Note with the same value.

---

## The flow

![Step by step](SM_USER_DOC.png)

The same flow as text (source of the picture: `SM_USER_DOC.dia`, edit it in Dia):

```
  ML.md (plain Markdown)
     │
     │  (1) Notebook: extract: headers ──────────► FREE, by rules (no AI):
     │                                              abbreviations, expansions, aliases,
     │                                              ">>>" shortcuts, link domains, broken links
     ▼
  (2) Anchors: "children of this Note are X"  ──►  ~19 decisions classify ~200 Notes
     │         + children-claim "USED-FOR ..."      (new children are classified automatically)
     ▼
  (3) Exclusions: fix the few wrong ones  ─────►  EXCLUDES on the anchor
     │
     ▼
  (4) Ontology: describe the classes  ─────────►  EXTENDS (hierarchy), EXPECTS (template),
     │                                              enum values + 1-sentence description
     ▼
  (5) Find the gaps: mf/missing query  ────────►  "30 Notes miss direction"
     │
     ▼
  (6) Fill the gaps:  by hand (fill-in rows)
     │                or Notebook > Wingman > Suggest Missing Values ─► #suggested ─► Review: Accept / Reject
     ▼
  (7) Ask & navigate: Recall by Semantics, Group by, Incoming, Find Similar
     │
     └──► (8) Keep it healthy: new Notes under anchors are classified for free;
              re-run the mf/missing and broken-link queries now and then
```

**Golden rule:** you make a few structural decisions and MindForger derives the rest. Derived claims are computed on the fly and
never written to files, so they cannot go stale. Only your decisions are stored, in `ai/ML.cave` next to `ML.md`.

---

## Before you start

* Open the repository; the Ontology Notebook is created when you use the first new relationship type, attribute or class.
* **Wingman (optional, only step 6):** in *Mind > Adapt > Wingman*, choose an `ollama` provider with a local model, for example
  `qwen3.5:2b` (CPU only, about 15 s per Note). Cloud providers work too, and MindForger asks once per session before sending any
  text out.
* **Show or hide it:** *Mind > Semantics* shows or hides the **Relationships** and **Attributes** tabs when you view and edit
  Notebooks and Notes, and the **Map** tab when you view them. Nothing is deleted when they are hidden.
* **Keyboard:** `Ctrl+Shift+J` shows the next tab, both when you view and edit a Notebook or Note.
* **Where claims are entered:** edit a Notebook or Note. The **Attributes** tab takes `attribute: value` (`price: 10000 CZK`); the
  **Relationships** tab takes `RELATIONSHIP target` (`USES ml/mse`). Type into the quick-add line and press Enter, then click
  *Remember*. *Pick Note...* and *Pick Class...* find the target for you - the latter shows
  all classes as a tree and lets you add a new class below its parent. Any part of a name is enough: `IS eval` offers the class
  `cls/evaluation-metric`, `USES rmse` the Note. Choose by arrows and Enter, or take the first one by Tab. A new class,
  relationship type or attribute is announced in its row, so that you notice a typo before saving. The words used here are defined in the [glossary](SM_GLOSSARY.md).

### What the icons mean

Every Notebook, Note, class or other thing in the Relationships tab, *Recall by Semantics* and *View > Ontology > Suggestions* is
shown as **icon, name · ID**, for example `📝 RMSE · ml/rmse`. The legend is below the lists (in *Recall by Semantics* and *View > Ontology* it is in the *Help* tab too), and the tooltip of
every row says it in words.

| Icon | Means | Example of an ID |
| --- | --- | --- |
| 📓 | Notebook | `ml` |
| 📝 | Note (the part before `/` is its Notebook) | `ml/rmse` |
| 🏷 | class - a kind of things, always starts with `cls/` | `cls/laptop` |
| 🌳 | taxonomy - the class at the root of a tree of classes (in *Pick Class...*, *Terms* and completion) | `cls/road-cycling` |
| ☑ | checkbox list item of a Note | `gift/thermos` |
| ◌ | free entity - exists in claims only, there is no Notebook or Note for it | `person/alice` |
| ⚠ | missing Note - the Notebook exists, but it has no such Note | `ml/gone` |
| ❓ | shared ID - more Notebooks or Notes have it, choose one in *View > Ontology > References* | `ml/rmse` |

A second icon, as 📏 in `📝 📏 RMSE · ml/rmse`, is the icon you gave to the class of the thing in the Ontology.

**`cls/`:** after `IS` and `EXTENDS` you can type just `laptop` - it is always the class and MindForger shows `cls/laptop` right
away. Anywhere else `laptop` is the Notebook (or a free entity) and `cls/laptop` is the class.

**What is the ID of this Note?** The first line of the **Relationships** and **Attributes** tabs says it, *Copy ID* copies it. In the
**Map** it is below the name. A Note which defines a class has two IDs: `cls/gravel-bike` is the class, which you use in claims and
queries, and *defined by* `mindforger-ontology/gravel-bike` is the Note which describes it.

### Manage the Ontology

*View > Ontology* (Ctrl+Shift+G) is the place to start. It has five tabs, a number in the title says how many things wait for you:

* **Terms** - all relationship types 🔗, attributes 🔶 and classes 🏷. Select one to read all about it.
* **Ontology Notebook** - which Notebook is your ontology and what is missing or wrong in it.
* **References** - claims which need your decision, see below.
* **Suggestions** - suggestions by Wingman to accept or reject.
* **Help** - how to create, use and change a taxonomy, and what the icons mean.

| Button | What it does |
| --- | --- |
| *Open* | opens the Ontology Notebook |
| *Change... / Choose...* | makes another Notebook the ontology: it gets tag `mindforger-ontology`, the others lose it |
| *Create* | creates a new Ontology Notebook with its sections, *Taxonomies* too |
| *Restore* | returns the deleted Ontology Notebook from limbo, with all your labels, colors and templates |
| *Repair* | adds the Notes you tick in the list of problems; your existing Notes are never changed |
| *New Taxonomy...* | adds the root of a tree of classes to *Taxonomies* and opens it |
| *Define* | adds a definition Note of the selected undefined term, so that you can describe it |
| *Customize* | the same for a standard term - for example to give `USES` your own label and color |

*Notebook > Make Ontology* makes the Notebook you are viewing the ontology, it asks first if there is another one.

You can rename the Ontology Notebook and its file as you like - MindForger knows it by the tag. There must be exactly one: if
there are more, MindForger asks you to choose and does not define new terms until you do. Your claims are saved anyway.

When you delete a Note which defines a term that is still used, MindForger warns you and shows how many things use it. Claims
are kept if you delete it anyway, only the look, description and template of the term are lost.

### Build a taxonomy

A taxonomy is a tree of classes for one area, for example machine learning or road cycling. You write it as nested Notes in the
Ontology Notebook:

```markdown
# Taxonomies
## Road cycling
### Bike
#### Gravel bike
### Component
#### Tire
```

1. *View > Ontology > Ontology Notebook > New Taxonomy...*, type *Road cycling*. The root Note is added to *Taxonomies* and opened.
   It is an ordinary Note with the relationship `IS mf/taxonomy`, the only claim you need - you can also write it by hand.
2. Add child Notes: *Note > New* creates a Note on the same level as the selected one, *Note > Demote* (`Ctrl+Right`) makes it a
   child. Each of them is a class and its parent Note is its super class. Use singular names which are unique in the
   whole Ontology, the text of the Note is the description of the class.

Then classify your Notes by the **most specific** class:

| Claim | Says | Generated |
| --- | --- | --- |
| `IS gravel-bike` | what the thing **is** | `IS bike`, `IS road-cycling` |
| `ABOUT cls/tire` | what it **deals with** - an article about tires is not a tire; `cls/` is needed | `ABOUT component`, `ABOUT road-cycling` |

Both can be on one Note, also from different taxonomies. Queries work on any level: `?x IS bike`, `?x ABOUT cls/road-cycling`,
all taxonomies: `?x IS mf/taxonomy`.

* **Reorganize** by moving, promoting or demoting the Notes: everything in the branch is reclassified, your other Notebooks are not
  changed.
* **New class** in *Pick Class...* with a parent from a taxonomy is added below that parent.
* A Note which is not a class says `IS NOT mf/class`. A class with a second parent says `EXTENDS` the other one.
* A taxonomy outside the Ontology Notebook has no effect, *View > Ontology* reports it.

### Classes, or Taxonomies?

There is only one kind of thing: a **class**. *Classes* and *Taxonomies* are two places where its Note can be.

| | *Classes* | *Taxonomies* |
| --- | --- | --- |
| what is there | classes without a place in a tree - also new ones you have just used | trees of classes, one for each area |
| parent class | none, or written: `EXTENDS metric` | the parent Note |
| how to get there | use a new class, it is added on save | *New Taxonomy...*, child Notes, or a new class with a parent from the tree |

* **Each class has one Note**, in one of the two sections. Two Notes with the same class are reported as defined more than once.
* **A class in *Classes* can stay there.** `person` or `book` need no taxonomy.
* **To put a class to a taxonomy, move its Note** below its new parent; nothing else changes, your Notes keep their claims. Remove
  the claim `EXTENDS` if it named another parent, otherwise the class has both.
* The word *category* is not used: a category in a taxonomy is a class.

### When MindForger asks which one you mean

You can edit, copy, rename and merge your files outside of MindForger. If it is then not certain which Note or Notebook a claim
belongs to, MindForger does not guess: it keeps the claim, warns you and lists it in *View > Ontology > References*. Select a
row, choose a decision and click *Apply*:

| Problem | Typical reason | You decide |
| --- | --- | --- |
| more things have this ID | a Notebook was copied with its `.cave` file | which copy keeps the ID and the references |
| claims lost their Note | two Notes have the same name and their `id:` was lost | which Note the claims belong to |
| is the new one the same thing? | a Note was deleted and another one with its name was created | yes, or no - it gets its own ID |
| there is no such Note | the Note was deleted or renamed in another editor | which Note the claims mean |
| claims lost their Notebook | the `.md` file was renamed, its `.cave` was not | which Notebook the claims belong to |

*Decide later* is always fine - nothing is lost. When you rename or copy files yourself, treat `ml.md` and `ml.cave` as a pair.

---

## Step 0: Write down your questions (5 minutes)

Write 3–5 questions you actually want answered, such as the table above. They decide what to model. **Do not model what no question
needs.** For ML, the questions are about which metric or loss belongs to which task, which direction is better, which model
architectures exist, and where a term is described.

## Step 1: Turn on the header grammar (1 click)

*Notebook > Edit* → **Attributes** → `extract: headers` → *Remember*.

The ML Notebook's headers already follow a convention, and MindForger now reads it:

| Header | You get |
| --- | --- |
| `RMSE: Root Mean Squared Error` | `abbreviation: RMSE`, `expansion: Root Mean Squared Error` (only if the letters really are an acronym) |
| `[methodology] ML pipeline \| Model pipeline` | `alias: Model pipeline` |
| `vLLM >>>` | `SHORTCUT-TO` → the Note where vLLM is described (a shortcut, not a second copy; works w/o this switch), `ALIAS` if it has the same name |

Link facts (`mf/domain`, `mf/attachment`, `mf/broken-link`) work in every Notebook without this switch.

**Check:** `?x HAS abbreviation: ?a` returns 56 rows. Click a row to open its Note.

## Step 2: Mark the tasks, then anchor the groups (about 20 minutes)

**2a. Name the targets.** Open *Regression problems* → **Relationships** → `IS ml-task` → *Remember*. Do the same for
*Classification problems* and *Clustering problems*. Each Note now has a stable ID, for example `ml/regression-problems` (shown dimmed
next to the name in Relationships).

**2b. Anchor.** Many Notes are just grouping Notes: *[Scorers] regression*, *[Loss] binomial*, *Encoder*... Select one in the
Notebook tree, then choose *Note > Semantics > Classify Children As...* and pick or type a class. A new class is added to the Ontology
automatically. To say more about all the children, add a `children-claim` in the anchor's **Attributes**:

| Anchor Note | `children-are` | `children-claim` |
| --- | --- | --- |
| [Scorers] regression | objective-metric | `USED-FOR ml/regression-problems` |
| [Scorers] binomial, [Scorers] multinomial | objective-metric | `USED-FOR ml/classification-problems` |
| [eval] regression | evaluation-metric | `USED-FOR ml/regression-problems` |
| [eval] binomial / multinomial classification | evaluation-metric | `USED-FOR ml/classification-problems` |
| [Loss] regression | loss-function | `USED-FOR ml/regression-problems` |
| [Loss] binomial, [Loss] multinomial | loss-function | `USED-FOR ml/classification-problems` |
| [Loss] distribution | loss-function | |
| Encoder / Decoder / Encoder-Decoder | language-model | `architecture: encoder` / `decoder` / `encoder-decoder` |
| Linear model, DT, Ensemble learning, Dimensionality reduction | ml-algorithm | |
| Clustering | ml-algorithm | `USED-FOR ml/clustering-problems` |
| Activation function | activation-function | |

Rules worth knowing:
* The anchor covers **all descendants**, so Notes added later are classified for free. The nearest anchor wins.
* `children-claim` values **accumulate** down the tree.
* Shortcut Notes (`Recall >>>`) are skipped, because they are described elsewhere, they are not instances.

**Check:** *Recall > Recall by Semantics* → `?x IS objective-metric`.

## Step 3: Fix the wrong ones (about 5 minutes)

Look at each class's results. Some descendants are not instances: a grouping Note (*Root / Square / Mean*), a helper (*s: Standard
deviation*), or a use case under *Encoder* (*NER*, *Sentiment classification*). Open the **anchor** Note → **Relationships** →
`EXCLUDES` + *Pick Note...* → *Remember*.

* `EXCLUDES` removes the named Note only. Its children stay anchored: the metrics under *Root / Square / Mean* are still metrics.
* For a single exception you can also write a negation on the child itself, for example `IS NOT objective-metric`.

In the ML Notebook, 14 exclusions were needed in total.

## Step 4: Describe the classes in the Ontology (about 10 minutes)

Open *View > Ontology*, tab *Ontology Notebook*, and click *Open* - it is the **MindForger Ontology** Notebook. Your new classes are under *Classes*. Edit the Notes:

| Ontology Note | Tab | Claims |
| --- | --- | --- |
| Classes / objective-function | Relationships | `EXPECTS USED-FOR`, `EXPECTS direction` (the template every metric and loss should fill) |
| Classes / objective-metric, evaluation-metric, loss-function | Relationships | `EXTENDS objective-function` (they inherit the template) |
| Classes / language-model | Relationships | `EXPECTS architecture` |
| Attributes / direction | Attributes | `datatype: enum`, `values: lower-is-better, higher-is-better` |
| Attributes / architecture | Attributes | `datatype: enum`, `values: encoder, decoder, encoder-decoder` |

**Write what each term means as the first paragraph of its Note text**, for example for *direction*: "Which value of a metric is
better". Describe enum values as list items: `- lower-is-better: errors, losses, distances` and `- higher-is-better: accuracy-like
scores`. People read it in tooltips, and Wingman reads it as well. When measured, a description alone **doubled** the local LLM's
accuracy, from 40 % to 80 %.

**Give the terms a look** in the Attributes tab of their Notes:

| Ontology Note | Attributes | You see |
| --- | --- | --- |
| Relationships / USED-FOR | `label: used for`, `reverse-label: employs`, `color: "#2e7d32"`, `object-class: ml-task` | "employs" in *Regression problems*, targets which are ML tasks offered first |
| Classes / loss-function | `label: loss function`, `icon: 📉` | 📉 next to every loss in relationships, queries and reviews |
| Attributes / direction | `label: better when` | "better when: lower-is-better" |

A new relationship type already has a `color` row - edit its value (the palette opens) rather than adding a second one. In the
quick-add line quote colors: `color: "#2e7d32"` (`#` starts a CAVE tag).

*View > Ontology* lists all terms with their descriptions and uses. *No description* tells you what to describe
next, *Unused* what to delete.

**Rename a class** by renaming its Note (or its attribute `class`): MindForger offers to use the new name in all Notebooks. **Add a
class** by hand: create a Note under *Classes* and add `IS mf/class` - its name becomes the name of the class.

Shortcut: fill one real Note completely, then use *Make Template* in its Attributes tab to turn its attributes into the `EXPECTS`
claims of its class.

## Step 5: Find the gaps (1 query)

`?x IS objective-function, ?x HAS mf/missing: ?what` → *Group by...* → `?what`.

The ML Notebook shows 31 incomplete Notes: 30 lack `direction` and 1 lacks `USED-FOR`. Each of those Notes also shows dimmed
*fill in…* rows in its editor.

## Step 6: Fill the gaps (manual or Wingman)

* **By hand** (precise, about 10 s per Note): open the Note → **Attributes** → choose the value of the *fill in…* row from the
  combo box.
* **With Wingman** (about 15 s per Note on a CPU): *Notebook > Wingman LLM > Suggest Missing Values* asks for every incomplete
  Note of the Notebook (30 Notes ≈ 8 minutes), shows progress with a *Stop* button, then opens *View > Ontology > Suggestions*. For a single
  Note use *Note > Wingman LLM > Suggest Missing Values*. Running it again asks only for Notes without a pending suggestion. Values
  are stored as **suggestions**: dimmed and italic, `#suggested`. They are **not facts**: queries ignore them unless *Include suggested*
  is ticked.
* **Review:** *View > Ontology > Suggestions* lists every suggestion in the repository. Sort by *Claim*, select a group, then
  **A**ccept or **R**eject. Accepted suggestions become plain facts. A rejected suggestion is stored as a negation and is never
  suggested again.

Wingman only picks from the enum values defined in step 4, and it never accepts anything by itself. Expect about 80 % of
suggestions to be right with a 2B model, so do review them.

## Step 7: Ask and navigate

| To... | Do |
| --- | --- |
| ask in your words | *Recall > Recall by Semantics* → **Ask**: "Which metrics should I minimize for regression?" - Wingman writes the query, MindForger runs it; *Open in Query* shows the whole table |
| find what uses a term | *View > Ontology > Terms*, select it (for example `mf/broken-link`), *Find Uses* - or right click it |
| find broken links | `?x HAS mf/broken-link: ?link` - it is among the suggested queries |
| point to a Note described elsewhere | *Note > New*: name it `X >>>` (or check *Shortcut Note >>>*) and *Choose Target...*, the link is added; *Follow Shortcut Note* (`Alt+Right`) opens it |
| fix shortcuts | `?x HAS mf/broken-shortcut: ?why` - all of them: `?x IS mf/shortcut-note` |
| see a Note at a glance | **Map** tab: classes are above the Note, incoming relationships on the left, outgoing on the right. Click a Note to open it, a class or an attribute to find what shares it; a dimmed `direction: ?` is expected by the class, but missing (click it to find what else misses it); *+ N generated* shows the rest, `Ctrl`+wheel zooms, drag moves it. Suggestions and negations are not shown |
| answer a question exactly | the **Query** tab (it suggests queries, and a double click opens the Note) |
| count things | *Group by...* a column, for example metrics per task |
| see what uses a task | open *Regression problems* → Relationships → **Incoming**: 14 metrics and losses (`EMPLOYS`) |
| list all instances of a class | open the class in the Ontology → Incoming (`HAS-INSTANCE`): 32 for *objective-function* |
| find things with the same value | double click an attribute, or right click → *Find Similar* |
| see backlinks | Incoming → `LINKED-FROM` |
| put a result in a Note | *Copy as Markdown* in the query dialog |

Ask shows what is running and for how long. You can switch tabs or close the dialog meanwhile: the answer will wait in the
Ask tab and the status bar tells when it is ready. *Stop* aborts the request and keeps your question.

In a query you can type a quoted alias instead of the ID: `"R square" HAS direction: ?d` finds the Note `R^2 | R2 | R square`.

## Step 8: Keep it healthy

* When you add a Note under an anchor, it is classified automatically and its template tells you what to fill in.
* Re-run these queries now and then: `?x IN ml, ?x HAS mf/missing: ?what` and `?x IN ml, ?x HAS mf/broken-link: ?l`.
* If a number is shown at *View > Ontology > References*, decide what the claims mean.
* When you rename a header, the abbreviation, expansion and alias claims follow it automatically.

---

## Cheat sheet

| Claim | Where | Meaning |
| --- | --- | --- |
| `extract: headers` | Notebook | read `ABBR: Expansion \| alias` and `X >>>` |
| `extract: list-items` + `item-class: gift` | Notebook | checkbox list items become things (for to-do and gift lists) |
| `children-are: class` | Note | descendants are instances of the class |
| `children-claim: USES ml/x` or `attribute: value` | Note | claim added to all descendants |
| `EXCLUDES <note>` | anchor Note | this one is not an instance |
| `IS NOT class` / `HAS NOT attribute: value` | any | negation (also what Reject stores) |
| `IS mf/taxonomy` | Ontology Note | its child Notes are classes, their parents are super classes |
| `ABOUT cls/class` | any | deals with the class (not its instance); templates do not apply |
| `EXTENDS class` | Ontology class | hierarchy; `?x IS parent` finds the children too |
| `EXPECTS attribute` / `EXPECTS RELATIONSHIP` | Ontology class | template; powers *fill in…* rows and `mf/missing` |
| `keywords: a, b, c` | Ontology class | category by keyword for list items |
| `label`, `color`, `icon` | Ontology term | how the term (and instances of a class) look |
| `reverse-label`, `subject-class`, `object-class` | Ontology relationship type | display name of the reverse relationship type; what it connects |
| `transitive: true` / `symmetric: true` | Ontology relationship type | queries follow chains / the relationship type is its own reverse |
| first paragraph, `- value: text` | Ontology Note text | description of the term and of its enum values |

## Known limits

* A directory with plain Markdown files (not a MindForger workspace) can't save ids of Notes. If more Notes have the same name
  there, reordering them in another editor can't be detected.
* There is no automatic named entity recognition. Things come from your claims, the rules above, or accepted suggestions.
* Classifying terse list items with a small CPU model is weak (about 30 % right), so treat it as a hint and always review.
