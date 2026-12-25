# Known Issues of Semantic Memory

Things which work as designed, but can surprise you: what happens, why, and what to do about it. Open questions and planned work
are in [README.md](README.md).

Marks: **[tested]** - run on the current code in a throwaway repository, **[book]** - stated by the CAVE book.

| # | Issue | Status |
| --- | --- | --- |
| K1 | The path up to the root says `IS` where it means *belongs to* | accepted (D60), to be reviewed after use on real data |
| K2 | More `/` in a name do not make a hierarchy | by design, the same as CAVE |
| K3 | `notebook/note/part` is reported as a missing Note | open |
| K4 | `IS cls/bike/tire` defines a class named `bike/tire` | MindForger asks *did you mean tire?* (D62) |

## K1: `IS` vs. `ABOUT` on the path to the root

**What happens.** You claim one class and MindForger shows all its super classes up to the root of the taxonomy, with the same
relationship:

| Claimed | Generated | Read it aloud |
| --- | --- | --- |
| `RMSE IS regression-metric` | `IS metric` | RMSE is a metric: **true** |
| | `IS machine-learning` | RMSE is a machine learning: **false** |
| `article ABOUT cls/tire` | `ABOUT cls/component` | the article is about a component: **true** |
| | `ABOUT cls/road-cycling` | the article is about road cycling: **true** |

**Why.** The levels of the tree are not of the same kind. *Metric* is a **kind of things**, so its instances can be listed.
*Machine learning* is a **domain**: things belong to it, but nothing is an instance of it. `IS` is right only for kinds. `ABOUT` is
right for both, therefore the problem is only with `IS`, and only at the root (or at any other level which is named as a domain).

It was decided to accept this: `IS` with the root of a taxonomy is read as **belongs to the domain**, below the root as **is a**
([SM_TAXONOMIES.md](SM_TAXONOMIES.md) §5.2).

**What it means for you:**

* **Queries are right, only the sentence is odd.** `?x IS machine-learning` finds everything classified in the domain.
* **It does not find what is *about* the domain.** That is the second query, `?x ABOUT cls/machine-learning`. Queries have no OR.
* **A template of the root applies to all instances in the domain.** `machine-learning EXPECTS direction` makes *direction* missing in every
  model and metric **[tested]**. Put `EXPECTS` to the class which really needs it.
* **`ABOUT` is not a repair of the `IS` path.** `RMSE ABOUT cls/regression-metric` says that the Note only deals with the metric: it
  is not listed as an instance and it gets no template. Choose by the leaf: is the thing one, or does it deal with one?

**What to do:**

* Leave it as it is, and read the root as a domain.
* Or name the root as a kind: *Machine learning concept* instead of *Machine learning*. `RMSE IS machine-learning-concept` is true
  and nothing else changes. `ABOUT` then reads worse: *about a machine learning concept*.

**Possible solutions**, none of them needs a migration, as the rows are generated and never stored:

| Option | `RMSE` gets | For | Against |
| --- | --- | --- | --- |
| A. now | `IS machine-learning` | no special case, one rule | false when read literally |
| B. own relationship for the root | `IN-DOMAIN machine-learning`, for `IS` and `ABOUT` | true, and one query finds the whole domain | a new term; the root is a special case in queries and templates |
| C. `ABOUT` for the root | `ABOUT cls/machine-learning` | no new term, one query finds the whole domain | blurs *is* and *deals with*: RMSE is not an article about machine learning |
| D. no row for the root | nothing | nothing false is shown | the domain is not visible on the Note |

**Recommendation:** stay with A while trying it on real data. If the sentence or the two queries bother you, choose B. It also answers
question 6 in [SM_TAXONOMIES.md](SM_TAXONOMIES.md) §7: one query for a whole domain.

A root which is a kind (*Laptop*, *Gift*) has no such problem: `my-laptop IS laptop` is true. B would have to keep `IS` for it.

## K2: more `/` in a name

**CAVE [book, §2.3].** *"A slash scopes it, and up to three segments read naturally as domain/entity/aspect"*:

```cave
lot/huila-26                 ; domain/entity
roaster/drum/temperature     ; domain/entity/aspect
```

* **The whole name is the identity.** `/` is a part of the name, not an operator. The book says it about attributes: *"the whole name
  counts"*, a query for `id` does not find `farm/id`.
* **No segment is "the name" and the rest "the scope".** The book gives no rule for splitting `a/b/c`, because nothing has to be split.
  With more `/`, each one only narrows what is before it, for the human reader.
* **Three is a recommendation, not a limit.** The book gives no maximum and describes no error for more segments.
* **It is not a hierarchy.** `roaster/drum/temperature` does not say that there is a `roaster/drum`, or that one is a part of the other.
  If it matters, it has to be claimed: `PART-OF`, `EXTENDS`, `IS`.
* **One exception:** the reliability of sources is matched by path prefix, the most specific one first: `source/q-grader/ana`, then
  `source/q-grader` (§11.4). MindForger does not have this feature.
* After a number `/` means *per*: `7.80 USD/kg`. In a context it is a part of the context: `@src:cupping/june`.

**MindForger does the same** **[tested]**: any number of `/` is accepted, stored and found by the whole name only.

| Query | Finds `ml/rmse USES roaster/drum/temperature`? |
| --- | --- |
| `?x USES roaster/drum/temperature` | yes |
| `?x USES roaster/drum` | no |
| `?x USES roaster` | no |

There is one addition: **the first segment has a meaning if it is a Notebook or a reserved word**. `ml/rmse` is the Note of the
Notebook `ml`, `cls/`, `mf/` and `mf-type/` are reserved. IDs made by MindForger have always one `/`, one in the name of a Note becomes `-`:
the Note *A/B testing* is `ml/a-b-testing` **[tested]**. Nesting of Notes is not in the ID, it is in `CHILD-OF`.

## K3: `notebook/note/part` is a missing Note

**What happens.** By the book `ml/rmse/formula` is a fine name for the aspect *formula* of `ml/rmse`. In MindForger everything
after `ml/` has to be a Note of the Notebook `ml`. There is none, so the object is shown with ⚠ and *View > Ontology > References*
asks what it means **[tested]**. The claim is kept and queries find it.

**Why.** A claim whose Note was deleted or renamed elsewhere looks the same, and that is the more common case.

**What to do.** Create a Note for the part, use an attribute (`formula: ...`), or start the name with something which is not a
Notebook: `metric/rmse/formula`.

**Possible solution:** do not report `ml/rmse/formula` if `ml/rmse` exists. Wait for a real case.

## K4: a path in the name of a class

**What happens.** `IS cls/bike/tire` works, but it creates one class named `bike/tire`. It has nothing to do with the classes `bike` and
`tire`: `?x IS bike` and `?x IS tire` do not find it **[tested]**, and the class is added to the Ontology on save under this name.

**Why.** It is K2 applied to classes: a path in the name is not a hierarchy. It is tempting, because tags in other tools
(`#bike/tire`) work this way.

**What to do.** Use the name only, `IS tire`. The place in the hierarchy is given by the taxonomy, so the class can be moved without
changing any claim ([SM_TAXONOMIES.md](SM_TAXONOMIES.md) §4.3).

**Solved by a question (D62).** A new class with `/` in its name is announced as *did you mean tire?* in its row and in *Pick Class...*. If it is
used, but not defined, *View > Ontology* asks too and *Repair* does not tick it. You can still use such a name: once it is
defined, nobody asks again.
