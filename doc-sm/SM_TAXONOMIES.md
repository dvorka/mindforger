# Taxonomies

Status: **implemented** (2026-12-25, D60), to be tried on real data and adjusted. Progress and the cross-check are in §8, open
questions in §7. Sections 2, 3 and 5 describe the state before the implementation and the reasons.

Marks: **[tested]** - run on the current code in a throwaway repository, **[code]** - read in the code,
**[opinion]** - judgment, open to dispute.

## 1. Short answer

* **A taxonomy is a tree of classes in the Ontology Notebook.** You write it as nested Notes. The position of a Note in
  the tree says what its parent is.
* **One claim makes a tree a taxonomy**: its root Note `IS mf/taxonomy`. Nothing else has to be written.
* **You choose the most specific class, MindForger shows the rest**: `RMSE IS regression-metric` gives *evaluation
  metric*, *metric* and *machine learning* as generated rows. They are never stored.
* **A taxonomy is a domain, and a Note can be in more of them**: it `IS` something in one and is `ABOUT` something in
  another (§5.1).
* **Most of it exists.** `IS`, `EXTENDS`, queries over sub classes and inherited templates work over a tree of any depth
  before **[tested]**. Three things were missing: the marker, the tree notation and the visible path.
* **The main risk is not technical.** An article about tires is not a tire. See §5.

```
You write                                      MindForger generates

# Taxonomies
## Machine learning     IS mf/taxonomy         cls/machine-learning
### Metric                                     cls/metric              EXTENDS cls/machine-learning
#### Evaluation metric                         cls/evaluation-metric   EXTENDS cls/metric
##### Regression metric                        cls/regression-metric   EXTENDS cls/evaluation-metric

Note RMSE               IS regression-metric   IS evaluation-metric, IS metric, IS machine-learning
```

## 2. What worked before

The tree `regression-metric > metric > machine-learning` was written as `EXTENDS` claims and queried:

| Need | Before |
| --- | --- |
| everything in a branch: `?x IS metric`, or in the whole tree: `?x IS machine-learning` | works **[tested]** |
| all classes of a branch: `?k EXTENDS+ machine-learning` | works **[tested]** |
| a class with two parents | works, it is shown below each of them **[tested]** |
| template of the root (`machine-learning EXPECTS direction`) applies to things in the leaves | works **[tested]** |
| the class is given by an anchor (`children-are`) instead of `IS` | works **[tested]** |
| choose a class in a tree | *Pick Class...* shows it **[code]** |
| **say that a tree is a taxonomy and has a name** | missing |
| **write the tree as a tree** | missing: every class needs its own `EXTENDS` claim |
| **see the classes up to the root on the Note** | missing: only the claimed class is shown **[tested]** |

## 3. How others do it

| Source | Pattern | What we take |
| --- | --- | --- |
| **RDFS / OWL** | `rdfs:subClassOf` is transitive, an instance of a class is an instance of all its super classes | exactly the generated path; `EXTENDS` and `IS` have this meaning already |
| **SKOS** | concepts linked by `skos:broader`, grouped in a `skos:ConceptScheme`, entry points are `skos:hasTopConcept` | a taxonomy is a **named thing with a root**. Only the direct parent is stated, the closure is a separate, derived relation (`skos:broaderTransitive`) |
| **SKOS** again | a scheme and a concept are disjoint: the taxonomy is not one of its categories | the argument against `IS machine-learning`, answered in §5.2 |
| **Thesauri** (ISO 25964) | three kinds of "broader": generic (rodent > rat), part (nervous system > brain), instance (capital > Paris) | only the generic one is a taxonomy here; parts have `PART-OF`, instances have `IS` |
| **W3C note**, classes as property values | a book *about* lions is not a lion: `dc:subject` points to the class, `rdf:type` does not | `ABOUT` is a different relationship than `IS`, see §5.1 |
| **Wikipedia** | a page is put only to the **most specific** category, not to its parents; *set* categories (*Cities in France*) differ from *topic* categories (*France*) | store the leaf only; the same difference of kind and topic |
| **Obsidian** nested tags | `#ml/metric`, a search for the parent finds the children | the same behavior of queries; **not** the path in the name - moving a branch would change every use |
| **Tana** supertags | a tag extends another one and gets its fields | templates inherited from the parents (we have it) |
| **CAVE** | `IS` + `EXTENDS`; templates are bound by `EXTENDS+`; "the taxonomy is the only widening mechanism" | no new verb, no new syntax; hierarchy is followed when asked, not copied to every thing |

**SKOS or classes?** SKOS is meant for looser hierarchies than ours, and it would bring a second hierarchy (`BROADER` next to
`EXTENDS`) with its own queries, dialogs and templates. We take its *idea* of a named scheme, not its vocabulary.

## 4. Proposal

### 4.1 How is a taxonomy indicated?

By one claim on its root Note in the Ontology Notebook:

```cave
mindforger-ontology/machine-learning IS mf/taxonomy
```

All Notes below it are its classes. `mf/taxonomy` is a new generated class, a sibling of `mf/class`.

| Option | Verdict |
| --- | --- |
| **`IS mf/taxonomy` on the root Note** | **recommended**: the same way as `IS mf/class` defines a class, can be queried (`?x IS mf/taxonomy`), survives moves and renames |
| tag `taxonomy` | invisible to CAVE, tags of the user get a hidden meaning |
| everything in the section *Taxonomies* | depends on the name of a Note; the section is useful for order, not as the marker |
| every root of the class tree is a taxonomy | no marker at all, but then `person` or `laptop` would be a taxonomy too |
| a Notebook per taxonomy | against D33 (exactly one Ontology); possible later if a tree is too big |

### 4.2 How is it written?

**The outline is the taxonomy.** In a taxonomy, a Note is a class and its parent Note is its super class. MindForger
derives the definition of the class, its name and `EXTENDS` from the position, in the same way as anchors do. Nothing is stored (D14).

```markdown
# Taxonomies
## Road cycling
### Bike
#### Race bike
#### Gravel bike
### Component
#### Tire
### Training
#### Interval training
### Race
#### Stage race
#### One-day race
```

* The editor is the one you know: new Note, promote, demote, move. Moving a branch **reclassifies everything in it**, no
  Note outside the Ontology is touched.
* The text of the Note is the description of the class (tooltips, Wingman), as today.
* Label, color, icon, `keywords` and `EXPECTS` are written to the Note when you need them, as today.
* A second parent is an ordinary `EXTENDS` claim on the Note.
* Existing definitions with stored `IS mf/class` can be moved into a taxonomy as they are.
* A Note which is not a class (a remark, a group) says `IS NOT mf/class`. Its children belong to the nearest class above it.
  Shortcut Notes (`X >>>`) are never classes.

This does not contradict *"an outline is not a taxonomy"* ([SM_MODELING_INDATA_VS_ONTOLOGY.md](SM_MODELING_INDATA_VS_ONTOLOGY.md) §4.5).
That is about Notebooks ordered for reading. This tree is written *to be* a taxonomy.

**Alternative**: store `IS mf/class`, `class:` and `EXTENDS` on every Note when it is saved. The code change is smaller, but
the claims become wrong whenever a Note is moved. Not recommended.

### 4.3 How are the categories named?

* **The term is *class*, not *category*.** It is what the glossary says, and a class in a taxonomy behaves in the same way
  as any other class. Two words for one thing would be a new *pointer / shortcut*.
* **A name is a singular noun which completes "X is a ..."**: *race bike*, *regression metric*. Not *bikes*, not *regression*.
* **The ID is the name only**: `cls/regression-metric`, never the path `cls/ml/metric/regression`. A path would change with
  every reorganization of the tree.
* **Names are unique in the whole Ontology.** *Regression* below *Metric* and below *Loss* would be one class. Write
  *Regression metric* and *Regression loss*. The Ontology check reports duplicates.
* **Rename** of the Note offers to rename the class in all claims (D55).

### 4.4 What does MindForger generate?

For every `IS` of a Notebook or Note, claimed or given by an anchor, all super classes up to the root (`ABOUT` a class works in the
same way, §5.1):

| Relationships tab of *RMSE* | | |
| --- | --- | --- |
| Custom | is | regression metric |
| Generated | is | evaluation metric |
| | is | metric |
| | is | machine learning |

* The order is from the nearest one to the root; the comment of the row says where it comes from:
  `machine-learning > metric > evaluation-metric > regression-metric`.
* **All classes get it, not only those in a taxonomy.** `book EXTENDS media` means the same with and without a marked root, and one
  rule is simpler than two.
* A class you have claimed yourself is not repeated. Your negation (`IS NOT metric`) hides the generated row, as with anchors.
* With more parents, every class is listed once.
* The *Map* shows only the claimed class, the others are collapsed as other generated claims.

**The rows are shown, but they are not facts.** Queries follow the tree themselves, so `?x IS metric` does not need them. If they were
facts, `RMSE IS ?c` would return four classes instead of one, and *Group by* class and the numbers of uses would count every thing
several times. CAVE does the same: the hierarchy is followed by the query, not copied.

### 4.5 Where do I use it?

| Where | Change |
| --- | --- |
| *Pick Class...* | roots of taxonomies have an icon; *New Class* with a parent in a taxonomy creates the Note **below that parent** |
| *View > Ontology > Terms* | taxonomies are recognizable |
| Relationships tab | generated rows (§4.4) |
| *Recall by Semantics* | example `?x IS mf/taxonomy` |
| Deletion of a class with uses | the warning exists (D46), it has to know derived classes too |

There is no new menu item or tree editor. The root is added by the button *New Taxonomy...* in *View > Ontology* (D64).

## 5. The hard part: what belongs to the tree?

### 5.1 Kind or topic?

`IS` is inherited, so **every level must be true for the thing at the bottom**. The test is to read it aloud:

| Claim | Read it | Verdict |
| --- | --- | --- |
| `RMSE IS regression-metric` | RMSE is a regression metric, is a metric | yes |
| `my-gravel-bike IS gravel-bike` | is a gravel bike, is a bike | yes |
| `RMSE IS regression` | RMSE is a regression | **no**, it is `USED-FOR` regression |
| `article-on-tubeless IS tire` | the article is a tire | **no**, it is *about* tires |
| `inner-tube EXTENDS wheel` | an inner tube is a wheel | **no**, it is a part: `PART-OF` |

Mixing these up is the well documented problem of Wikidata, see SM_MODELING_INDATA_VS_ONTOLOGY.md §4.6.

Many Notes are *about* something and are not an instance of anything. For them the class is the target of `ABOUT`:
`article-on-tubeless ABOUT cls/tire`.

**`IS` and `ABOUT` can be combined on one Note**, any number of them, from any taxonomies **[tested]**:

```cave
; a paper which predicts the power of a cyclist by a regression model
ml/power-paper IS paper                       ; what it is
ml/power-paper ABOUT cls/regression-model     ; taxonomy Machine learning
ml/power-paper ABOUT cls/interval-training    ; taxonomy Road cycling
```

| | `IS` | `ABOUT` |
| --- | --- | --- |
| says | what the thing **is** | what it **deals with** |
| target | always a class, `cls/` is optional | a class, but also a Note or a person; a class needs `cls/` |
| path up to the root | generated | generated, for targets which are classes: about a tire is about a component |
| templates (`EXPECTS`) | apply | **do not apply** **[tested]**: an article about a bike has no weight |
| listed as an instance of the class | yes | no |

What has to be added:

* **`ABOUT` as a standard relationship type**, reverse `SUBJECT-OF`. SM_ONTO_MODELING.md uses this pair as a custom one, a definition in the
  Ontology keeps its precedence.
* **Queries of sub classes.** `?x ABOUT cls/road-cycling` finds only things about the root itself now **[tested]**. The longer form
  works: `?x ABOUT ?c, ?c EXTENDS* road-cycling` **[tested]**. The short one should do the same. One rule for all relationships:
  **a class as the target means the class and its sub classes** (`EXTENDS` itself excepted). `IS` behaves so today.

### 5.2 Is the root one of the classes?

You asked for the path *up to the root*. For *Metric* it is right, for *Machine learning* it reads badly.

| Option | `RMSE` gets | Pros and cons |
| --- | --- | --- |
| **A. The root is a class** | `IS machine-learning` | `?x IS machine-learning` finds everything and the root can have a template, both **without any new code**. The sentence is false when read literally |
| B. The root is only a name | `IN-TAXONOMY machine-learning` | correct, as in SKOS. A new generated relationship, special cases in queries and templates |
| C. The path stops below the root | nothing | correct, but the most useful query is lost |

**Decided: A.** The author's reading: **a taxonomy defines a semantic domain (scope), and the Note is a part of it**. So `IS` with
a root says *belongs to the domain*, below the root it says *is a*. The test in §5.1 applies to the levels below the root.
The row is generated and never stored, so changing A to B later needs no migration.

**Everything in a domain** is then two queries, as a Note can belong to it in two ways: `?x IS road-cycling` and
`?x ABOUT cls/road-cycling`. Queries have no OR (D52). One query for both would need a generated relationship, e.g.
`IN-DOMAIN road-cycling` (question 6).

### 5.3 How big should it be?

* **Start from questions** (SM_ONTO_MODELING.md): a class nobody asks for, and which has no template, is not needed.
* **Three or four levels are enough** for a personal repository **[opinion]**.
* **One dimension per tree.** *Regression* and *classification* are what a metric is used for, not a kind of metric. If a branch repeats
  under several parents, it is a relationship.

## 6. Implementation

All logic is in `lib/`, the UI only shows it. This is the plan as it was agreed, §8 says what was done.

1. **Marker**: class `mf/taxonomy` in `SemanticVocabulary`.
2. **Derived definitions**: one function in `Semantics` gives a Note in a taxonomy its claims `IS mf/class`, `class: <slug of the
   name>` and `EXTENDS <class of the parent Note>`, next to `anchorClaims()`. The vocabulary, facts, rename and deletion read a definition
   via `definedClass(frame)`, which knows stored claims only **[code]**. They have to use stored + derived claims.
   **This is the main part of the work and the main risk.**
3. **Path**: `getSystemRows()` adds the super classes from the existing `getClassClosure()`. It must not be in `systemRows()`,
   which feeds the facts (§4.4).
4. **`ABOUT`**: standard relationship type, and one condition in `SemanticQuery`: sub classes are accepted for every relationship with a
   class as the target, not only for `IS`.
5. **New class below its parent**: `defineTerm()` inserts the Note to the taxonomy of the parent.
6. **UI**: icon of the root in *Pick Class...* and *Terms*, example query.
7. **Tests**: tree to classes, move of a branch, duplicate names, second parent, cycle, negation, anchor, rename, deletion, `IS` and
   `ABOUT` from two taxonomies; path is not among facts, templates do not apply to `ABOUT`.
8. **Docs**: glossary, user guide, decision log, `Changelog`.

Steps 1, 3 and 4 are useful alone: the path would work with `EXTENDS` written by hand. The tree notation can follow.

### Not in the first version

* One query for a whole domain (question 6).
* Taxonomies outside the Ontology Notebook. *In-data* definitions are still an open question.
* Order of siblings (`backlog > ready > done`) and closed taxonomies. They stay in the backlog; ordered values are an enum attribute today.
* Import and export of SKOS, and taxonomies suggested by Wingman.
* When CAVE export is built (P-10), derived `EXTENDS` has to be written out, otherwise other CAVE tools would not see the tree.

## 7. Questions to decide

| # | Question | Recommendation | Answer |
| --- | --- | --- | --- |
| 1 | Is the root a class, so that `RMSE IS machine-learning` is generated (§5.2)? | yes | **yes**: a taxonomy is a domain, the Note is a part of it |
| 2 | Classify Notes by *what they are*, or also by *what they are about* (§5.1)? | `IS` first | **both, combined on one Note**; `IS` is more common |
| 3 | Is the tree given by nested Notes (§4.2)? | yes | **yes**, implemented to be tried on real data |
| 4 | *Class*, or *category* in the UI (§4.3)? | class, one word for one thing | open; implemented as recommended |
| 5 | Path for all classes, or only for those in taxonomies (§4.4)? | all, one rule | open; implemented as recommended |
| 6 | One query for everything in a domain, `IS` and `ABOUT` together (§5.2)? | not now, two queries are enough to start | open; not implemented |
| 7 | Icon of a taxonomy: 🌳? | yes | open |
| 8 | A taxonomy outside the Ontology Notebook has no effect and *View > Ontology* reports it. Right? | yes, D33 | open |
| 9 | Should the reverse query widen too: `cls/road-cycling SUBJECT-OF ?x`? Now it finds only things about the root itself | not now, use `?x ABOUT cls/road-cycling` | open |
| 10 | Should a new Ontology Notebook have the section *Taxonomies*? | no: the check would report it as missing in every existing one | **yes** (D63): *Create* makes it and *Repair* adds it to existing ones. It is for order only, the marker is still `IS mf/taxonomy` |

**Experiment**: write both trees, three levels deep, and classify ten real Notes from each area. Watch for:

* **a Note with no good class**: is a class missing, or is it only `ABOUT` something?
* **a class which fits two places**: a second parent, or another dimension (a relationship)?
* **a name used twice**: *regression* below *metric* and below *loss*,
* **a level nobody would ask for**: leave it out.

## 8. Implementation checklist

- [x] marker `mf/taxonomy`, can be claimed and completed as `mf/class` (§4.1)
- [x] derived definitions of nested Notes: `Semantics::indexTaxonomies()`, read via `frameOf()` (§4.2)
- [x] ontology check: duplicate names, taxonomy outside of the Ontology (§4.3)
- [x] rename of a class defined by its position: `getDefinedClass()`, `renamedClass()` (§4.3)
- [x] path up to the root for `IS` and `ABOUT`: `superClassRows()`, rows, not facts (§4.4)
- [x] *Map*: the path is collapsed, `SemanticRow::inherited` (§4.4)
- [x] new class below its parent in a taxonomy: `defineTerm()` (§4.5)
- [x] warning before a derived class with uses is deleted (§4.5)
- [x] `ABOUT` / `SUBJECT-OF`; completion offered `cls/` IDs already (§5.1)
- [x] a class as the target of any relationship: define, rename, delete (`CaveId::isClassObject()`), query with sub classes (§5.1)
- [x] UI: icon of a taxonomy in *Pick Class...*, *Terms* and completion, help of the editor and of queries
- [x] unit tests: `CaveTestCase.Taxonomy*`, `CaveTestCase.NewClassInTaxonomy`
- [x] glossary, user guide, decision log, README, `Changelog`
- [x] cross-check with this document, build w/o warnings, all tests
- [x] follow-up: *Help* tab in *View > Ontology* (D61), question for `/` in the name of a class (D62), section *Taxonomies* (D63),
  button *New Taxonomy...* (D64)

## Sources

* [SKOS Primer](https://www.w3.org/TR/skos-primer/) and [SKOS Reference](https://www.w3.org/TR/skos-reference/): direct vs.
  transitive hierarchy, concept schemes, top concepts, disjointness of a scheme and a concept (S9)
* [Representing Classes As Property Values on the Semantic Web](https://www.w3.org/TR/swbp-classes-as-values/), W3C Working Group Note
* [Wikipedia:Categorization](https://en.wikipedia.org/wiki/Wikipedia:Categorization): the most specific category, topic and set categories
* [ISO 25964](https://en.wikipedia.org/wiki/ISO_25964): generic, part and instance hierarchy; read as search summaries, not the standard
* [Obsidian: tags](https://obsidian.md/help/tags); read as a search summary
* [Tana: supertags](https://tana.inc/docs/supertags)
* CAVE book, §13.1 *Expectations are claims*

RDFS and OWL are described from general knowledge.
