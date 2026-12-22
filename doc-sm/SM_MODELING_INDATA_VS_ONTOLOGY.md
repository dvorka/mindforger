# Where Do Definitions Live: in the Data, or in the Ontology?

Status: **for discussion, nothing is decided** (2026-12-22). The current implementation (exactly one Ontology Notebook,
D33 in [SM_DESIGN.md](SM_DESIGN.md)) is deliberately *not* used as an argument.

Marks: **[tested]** - run on the current code in a throwaway repository, **[code]** - read in the code,
**[opinion]** - judgment, open to dispute.

## 1. Short answer

* **In-data definitions are not a wrong idea for classes.** They are feasible, and they remove a real duplicity: the
  Note *Evaluation metric* already explains what an evaluation metric is.
* **They are a poor idea for relationships and attributes.** `USED-FOR` or `direction` have no natural Note in the data.
  A place for them is needed anyway, so in-data can never be the only mechanism.
* **The price is not technical.** It is ownership (whose definition is it?), life cycle (what if the Note goes away?)
  and discipline (is this Note a kind, or a chapter?).
* **Copying the outline into the Ontology is wrong in both approaches**, because an outline is not a taxonomy (§4).

## 2. The two approaches

Both have the same built-in core: `IS`, `EXTENDS`, `USES`, `price`, ... The question is only where **your** terms are defined.

### A. In-data: the Notes are the ontology

A Note which explains a concept also defines the class. The Ontology Notebook has only what has no home in the data.

```cave
; ai/ML.cave
ml/evaluation-metric IS mf/note
ml/evaluation-metric IS mf/class                    ; this Note defines a class ...
ml/evaluation-metric HAS class: evaluation-metric   ; ... of this name
ml/eval-regression HAS children-are: evaluation-metric
```

The text of the Note is the description of the class.

### B. Ontology: definitions are separate from the data

Every class, relationship and attribute has its Note in `mindforger-ontology.md`. Notebooks only use the terms.

```cave
; mindforger-ontology.cave
mindforger-ontology/evaluation-metric IS mf/class
mindforger-ontology/evaluation-metric HAS class: evaluation-metric

; ai/ML.cave
ml/eval-regression HAS children-are: evaluation-metric
```

The Note *Evaluation metric* in ML stays an ordinary Note. It has no formal connection to the class.

## 3. Pros and cons

| | A. In-data | B. Ontology |
| --- | --- | --- |
| Explanation of a term | **written once**, where you already have it | written twice, or (more likely) left empty |
| Effort to start | **low**: mark a Note you have | another Note to write and maintain |
| Context | **the definition is among its instances** | out of context, in another file |
| Moving a Notebook elsewhere | **takes its classes along** | arrives with undefined classes |
| Who owns a name | unclear if two Notebooks define it | **one place, one owner** |
| Deleting or rewriting a Note | may change the model of the whole repository | **no effect on the model** |
| Relationships and attributes | no natural home | **the same place as classes** |
| Kind vs. chapter | easy to confuse, both are Notes in one tree | **separation makes you think about it** |
| What a claim is about | the Note, or the class? | **clear** |
| Review of the model | needs a view over all Notebooks (the Ontology dialog lists all terms) | **read one Notebook** |
| Cooperation in Git | **changes are spread over files** | one file everybody edits |
| Risk in the long run | many inconsistent classes | an abandoned Ontology with empty definitions |

## 4. Why in-data only might be a wrong idea

From the strongest argument to the weakest.

### 4.1 Relationships and attributes do not live in the data

You have a Note about *evaluation metrics*, but hardly one about `USED-FOR` or `direction`. These terms need a reverse
name, data type, values or unit, and they are shared by all Notebooks. So "in-data only" is really "classes in the
data, the rest in the Ontology": **two places to look at instead of one**. That is acceptable, but it is a cost.

### 4.2 Nobody owns a name

Class names are global, Notes are local. *Model* means something else in ML, in software design and in photography.

* **[tested]** ML and Statistics both defined `evaluation-metric`. One definition was used, the other was ignored, and which
  one was decided by the order of loading. Ontology check reports the duplicate, the editor does not.
* Names per Notebook (`ml:evaluation-metric`) would solve it, but the classes would no longer be shared, and queries over
  more Notebooks are the main reason to have them.

B does not prevent the clash of *meanings*, but you meet it while defining the term, not months later.

### 4.3 Editing knowledge changes the model

You split, rename, merge and delete Notes all the time, because that is what a notebook is for. A definition should change
rarely.

* **[tested]** When the defining Notebook was missing, the class lost its description and its parent. The query for the parent
  (`?x IS measure`) then returned **nothing instead of 3 results, without any warning**.
* The next save which used the class also **defined it again, empty, in the Ontology**, where it would win even after the
  original Notebook is back. **Fixed** (D43): save defines only terms which nobody has used yet.

The second one was a flaw of the implementation. The first one is inherent to A.

### 4.4 A Note and a class are two different things

A Note has the date when it was created, tags such as `todo` and the number of reads. None of it is true about the class. And the other way round: does `EXTENDS` on that Note say something about the text, or about the concept?

* **[tested]** `?x EXTENDS cls/measure` returned both `ml/evaluation-metric` and `cls/evaluation-metric`: one statement, two
  subjects.

The IDs do differ (`ml/...` vs. `cls/...`), so the machine can cope. OWL 2 allows it too and calls it *punning*. The
confusion is on the side of the human.

### 4.5 An outline is not a taxonomy

The ML Notebook is ordered for reading:

```
Loss function        > [Loss] regression, binomial, multinomial, distribution
Scoring metric       > [Scorers] regression, binomial, multinomial
Evaluation metric    > [eval] regression, binomial, multinomial > MAPE
ML solves            > Regression problems, Classification problems
```

* *Evaluation metric* is a kind. *[eval] regression* is a chapter: a kind **and** a purpose. *MAPE* is an instance. All of
  them look the same: a Note with children.
* *Regression* is there three times as a chapter, because it is another dimension: `USED-FOR`, not a class.
* **[tested]** With the class and `children-are` on *Evaluation metric*, the chapter *[eval] regression* became an evaluation
  metric too.

A does not cause this mistake, but it invites it: if some Notes are classes, why not all of them? B invites a different
version of it: copying the outline to the Ontology.

### 4.6 It went wrong elsewhere

Wikidata is the largest experiment with A: classes are ordinary items, like everything else. Mixing up *instance of* and
*subclass of* is its well documented problem:

* a 2016 study reports classification problems in 87.5 % of the 17,819 examined classes in multi-level taxonomies,
* the 2021 re-analysis found millions of occurrences, and work from 2025 still sees it as a significant issue.

**Properties are different**: a new one has to be proposed and discussed first. So even Wikidata keeps classes in the data
and relationships under control, the same split as in §4.1.

To be fair, Wikidata has thousands of editors and you are one. The confusion of kinds and instances applies to you, the
scale does not. Tana, a personal tool closer to MindForger, puts the definitions of supertags (its classes) to a separate
*Schema* by default.

## 5. Which arguments against in-data do not hold

* **"It is not feasible."** It is. **[tested]** A class defined in ML is loaded, described by the text of its Note, has its
  parent, and is found by queries.
* **"It would be slow."** **[code]** Claims of all Notebooks are read in both approaches. There is no reason to expect a
  difference (not measured).
* **"Definitions could not be found."** The Ontology dialog lists all terms, wherever they are defined. One **list** does not
  require one **place**.
* **"A Note and a class cannot be told apart."** Technically they can, see §4.4.
* **"It is not clean."** Neither is an Ontology with 50 empty definitions.

## 6. How self-describing would the data be?

Less than it sounds:

* **The `.md` file alone describes nothing.** The meaning is in the `.cave` file next to it.
* **A Notebook describes only the classes it owns.** If Statistics uses `evaluation-metric` from ML, it depends on ML in the
  same way as it would depend on the Ontology. The dependency is just harder to see.
* **Relationships and attributes stay outside** (§4.1).

What remains is real, though: a Notebook about one domain carries the vocabulary of that domain and explains it.

## 7. Why Ontology only might be a wrong idea

It deserves the same honesty:

* **Nobody will write the definitions.** Whoever explained a term in the notes will not explain it again. An Ontology of
  names without descriptions is only a list of tags - and Wingman needs the descriptions (SM_ONTO_MODELING.md §1.4).
* **The knowledge is cut in two.** The class does not know your best text about it, and that Note does not know it is about a
  class.
* **It is a tax on every new idea**, paid in a different file than the one you are thinking in.
* **It collects rubbish.** Every new name is defined on save, including typos and experiments.
* **It suits a library, not a notebook.** MindForger is a *thinking* notebook: concepts are born in the notes.

## 8. What each approach needs to work

| A. In-data | B. Ontology |
| --- | --- |
| a visible action to make a class from a Note - the editor refuses `IS mf/class` now **[code]** | a class has to be able to point to the Note which explains it, or the text is duplicated |
| the user has to decide when two Notes define one name | a way to find and remove unused terms |
| a warning before a defining Note is deleted | a warning when a class has no description |
| a missing definition must not be replaced by an empty one silently (done, D43) | definitions close at hand while writing a Note |
| a visible difference between a Note which defines a class and an ordinary one | |

## 9. Verdict [opinion]

| Term | Best home | Why |
| --- | --- | --- |
| relationship, attribute | Ontology | no home in the data, shared by all Notebooks |
| class shared by more Notebooks (`person`, `book`) | Ontology | no Notebook should own it |
| class of one domain with its own Note (`evaluation-metric`) | **either** - the real question | in-data saves writing, the Ontology is more stable |
| chapter (*[eval] regression*) | nowhere, it is not a class | `children-are` + `USED-FOR` |
| instance (*MAPE*) | data | |

So the dispute is about **one row of the table**. For it there are two honest solutions:

1. **The Note is the class** (A): nothing is written twice, the model depends on the life of the Note.
2. **The class in the Ontology points to the Note** (B with a link): the text is still written once, and if the Note goes
   away, only the description is lost. The class, its parent and its instances stay.

I lean to the second one: it keeps the main advantage of A (§3, the first row) and avoids §4.2 and §4.3. Its price is one more
Note per class, and a Notebook which is not self-contained when it is moved elsewhere. **If self-contained Notebooks matter to
you more than a stable model, the first one is right.**

## 10. Questions to decide

1. **Will you move or share single Notebooks with their meaning?** Yes speaks for A, no for B.
2. **How many classes will be used in more than one Notebook?** Most of them: B. Only a few: A.
3. **When you delete a Note, may the model change?** No: B. Yes, with a warning: A.
4. **Should an Ontology make sense to somebody who reads only the Ontology?** Yes: B.
5. **May there be two ways to define a class?** Allowing both is flexible, but there will always be two places to look.
   One rule is easier to explain.

**Suggested experiment** before any code: model *[eval] regression* and one Notebook of a different domain in both ways. Write
down every moment when you did not know where something belongs. The approach with fewer such moments wins.

## Sources

Read as search summaries, not as full papers:

* [Evidence of Large-Scale Conceptual Disarray in Multi-Level Taxonomies in
  Wikidata](https://semantic-web-journal.net/content/evidence-large-scale-conceptual-disarray-multi-level-taxonomies-wikidata-0)
* [Type or Individual? Evidence of Large-Scale Conceptual Disarray in Wikidata
  (2021)](https://nemo.inf.ufes.br/wp-content/papercite-data/pdf/type_or_individual_evidence_of_large_scale_conceptual_disarray_in_wikidata_2021.pdf)
* [Diagnosing and Mitigating Semantic Inconsistencies in Wikidata's Classification
  Hierarchy (2025)](https://arxiv.org/html/2511.04926v2)
* [Class Order Disorder in Wikidata and First Fixes](https://arxiv.org/pdf/2411.15550)
* [Wikidata: Property proposal](https://www.wikidata.org/wiki/Wikidata:Property_proposal)
* [Tana: supertags](https://tana.inc/docs/supertags)

*Punning* in OWL 2 is described from general knowledge.
