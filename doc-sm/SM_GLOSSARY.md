# MindForger Semantic Memory: Glossary

One concept, one name. The **UI and the user documentation** use the words in the first column; **CAVE syntax,
`.cave` files and the code** use the CAVE / code names. Technical documents may use both, the UI never shows the
CAVE / code name when a UI name exists.

RDF / OWL names are listed for orientation: they are the established vocabulary of the field, but neither the UI nor
the code has to follow them.

## Naming rules

| Say (UI, user docs) | Not | Because |
| --- | --- | --- |
| **semantic memory** | semantic layer | facts and concepts distilled from Notes (D21) |
| **relationship** | verb | one connection: *RMSE USES core*; a verb is CAVE grammar |
| **relationship type** | relationship, verb | the kind of a connection: `USES`; it is what the Ontology defines (D58) |
| **attribute** | key, property | the UI column is *Attribute*, the CAVE name of its name is *key* |
| **to** (column), **target** (text) | object | "used for → Regression problems" reads naturally |
| **class**, **instance** | type, category | *type* is a MindForger Note type (`mf-type/...`) |
| **suggestion** | proposal, guess | CAVE convention `#suggested` |
| **Notebook**, **Note** | O, N, outline | O / N are abbreviations of the technical documents |

## Terminology side by side

**MindForger** is the UI name, **RDF / OWL** the W3C name (incl. RDFS, SKOS, SHACL and SPARQL where they have the
better match), **CAVE** the word of the CAVE book or its syntax, **Code** the C++ / `.cave` name.
`≈` = close, but not the same; `-` = no counterpart; ⚖ = the vocabularies clash, see [Open naming
decisions](#open-naming-decisions).

### Things and identity

| MindForger | RDF / OWL | CAVE | Code | Meaning | Example |
| --- | --- | --- | --- | --- | --- |
| **Thing** ⚖ | individual, `owl:Thing`; ≈ resource | entity | `SemanticTarget` | anything claims are about: a Notebook, a Note, a free entity or a list item | *RMSE* |
| **Notebook**, **Note** | individual | entity | O, N, `Outline`, `Note` | MindForger documents; every Notebook and Note can have semantic memory | `ml.md`, *RMSE* |
| **Free entity** ⚖ | individual | entity | foreign frame subject | a thing without its own Note, described in a `.cave` file | `person/alice` |
| **List item** | individual | entity | `SemanticItem` | a checkbox item that becomes a thing (Notebook `extract: list-items`) | `gift/lego-set` |
| **ID** | ≈ IRI (global, an ID is local) | name | CAVE ID | short, human friendly, stable identifier of a thing (D2); shown after `·` next to its name | `ml`, `ml/rmse`, `cls/laptop` |
| **Kind** | - | - | `ThingKind` | what an ID stands for: 📓 Notebook, 📝 Note, 🏷 class, ☑ list item, ◌ free entity, ⚠ missing Note, ❓ shared ID (D31, D36) | 📝 *RMSE* · `ml/rmse` |
| **Note ID** | ≈ `dcterms:identifier` | - | `id:` metadata, `mf/id` | 4 Crockford Base32 characters in the Note metadata that keep the ID through renames (D1) | `y10` |
| **Shared ID** | - | - | `ThingKind::AMBIGUOUS` | an ID which more Notebooks or Notes have, e.g. copied files; it means none of them until the user decides (D36) | `ml` |
| **Detached claims** | - | - | `mf/detached` | claims whose Note was not found; kept until the user decides (D36) | |
| **Alias** (attribute) | `skos:altLabel` | - | `alias:` | another name of a thing, a text | `alias: Marketka` |
| **Alias** (relationship) | ≈ `owl:sameAs` | `ALIAS` | `ALIAS` | two IDs denote one thing | `X ALIAS Y` |
| **Sidecar** | ≈ RDF document (Turtle file) | `.cave` file | `.cave` file | the semantic memory of a Notebook, next to its Markdown | `ml.md` → `ml.cave` |

### Statements

| MindForger | RDF / OWL | CAVE | Code | Meaning | Example |
| --- | --- | --- | --- | --- | --- |
| **Claim** ⚖ | statement, triple | claim | `CaveClaim` | one statement about a thing: an attribute or a relationship | |
| - (the thing itself) | subject | subject | subject | what the claim is about | *RMSE* |
| **Attribute** ⚖ | data property assertion | attribute claim, `subject HAS key: value` | key + value | a claim giving a thing a value; *Attribute* is shown by its key's label | `price: 10000 CZK` |
| **Value** | literal | value | value | what an attribute says; its editor depends on the datatype | `10000 CZK` |
| **Relationship** | object property assertion | relation claim, `subject VERB object` | verb + object | a claim connecting a thing to a target; its type is a CAVE verb, shown by its label | *RMSE* used for *Regression problems* |
| **To / target** | object | object | object | the thing a relationship points to | *Regression problems* |
| **Reverse relationship** ⚖ | inverse property, `owl:inverseOf` | reverse reading, `REVERSE` | `reverse` | the same relationship seen from the target (in *Incoming*) | USED-FOR ↔ EMPLOYS |
| **Qualifiers** ⚖ | ≈ axiom annotation, reification | context, tag, confidence, comment | `@context #tag @ 90% ; comment` | optional parts of a claim | `@src:invoice` |
| **Negation** | negative property assertion; for classes `owl:complementOf` | negation, `NOT` | `NOT` | a claim that something is false - also what *Reject* stores | `IS NOT objective-metric` |
| **Custom** claim | asserted statement | claim | persisted claim | written by the user (or accepted), stored in the sidecar, editable | |
| **Incoming** claim | statement w/ the thing as object | reverse reading | reverse view | a claim of another thing whose target is this thing, shown w/ the reverse relationship | `LINKED-FROM`, `employs` |
| **Generated** claim | - | - | generated claim | computed from what MindForger knows (structure, tags, metadata), never stored | `IN ml`, `mf/created` |
| **Derived** claim | ≈ inferred (entailed) statement | ≈ derived claim (`cave derive`, stored) | rule output | computed by extraction rules (anchors, header grammar, links, list items), never stored (D14) | `IS loss-function` |
| **Suggestion** | - | `#suggested` claim (convention) | `#suggested` claim | proposed by Wingman, not a fact until accepted; rejected ones are never suggested again | `direction: lower-is-better` |
| **Fact** | ≈ statement of the graph, asserted or inferred | ≈ current belief | `SemanticFact` | what queries see: custom, generated and derived claims (suggestions only on request) | |

### Ontology

| MindForger | RDF / OWL | CAVE | Code | Meaning | Example |
| --- | --- | --- | --- | --- | --- |
| **Ontology** | ontology (its TBox), vocabulary | vocabulary | Ontology Notebook | the vocabulary: relationships, attributes and classes, one definition Note per term; exactly one Notebook w/ tag `mindforger-ontology` (D33) | `memory/mindforger-ontology.md` |
| **Term** | vocabulary term; OWL 2 says *entity* | verb, attribute, type | `SemanticTerm` | a relationship type, attribute or class | USED-FOR, `direction`, `loss-function` |
| **Relationship type** | object property, `owl:ObjectProperty`; predicate | verb | `VerbTerm`, `mf/verb` | a kind of connection between things | USED-FOR |
| **Attribute** (type) ⚖ | datatype property, `owl:DatatypeProperty` | attribute | `AttributeTerm`, key, `mf/attribute` | a kind of value a thing has | `direction` |
| **Class** ⚖ | class, `owl:Class` | type | `ClassTerm`, `mf/class` | a kind of thing; its ID has the prefix `cls/` (D29) | `cls/loss-function` |
| **Instance** | individual, instance; `rdf:type` | instance, `X IS type` | `X IS class` | a thing of a class (or of its sub classes) | *MSELoss* |
| **Sub class** | subclass, `rdfs:subClassOf` | `EXTENDS` | `extends`, `EXTENDS` | a special case of a class; its instances are instances of the parent too | `loss-function` extends `objective-function` |
| **Taxonomy** | class hierarchy; `skos:ConceptScheme` is the nearest idea | `EXTENDS` tree | `mf/taxonomy`, `ClassTerm::taxonomy` | a tree of classes in the Ontology written as nested Notes: the root says `IS mf/taxonomy`, a parent Note is the super class; it is a semantic domain (D60) | *Machine learning > Metric > Regression metric* |
| **About** | `dc:subject`, `foaf:topic` | - | `ABOUT`, `SUBJECT-OF` | what a thing deals with, it is not its instance; a class needs `cls/`, templates do not apply | an article `ABOUT cls/tire` |
| - (not built) | subproperty, `rdfs:subPropertyOf` | - | - | a special case of a relationship | |
| **Definition** | declaration + annotations | declaration, `X IS verb` | definition frame `IS mf/verb \| mf/attribute \| mf/class` | the Note that defines a term: its text documents it, its attributes give its look | *Ontology / Relationships / USED-FOR* |
| **Label** | `rdfs:label`, `skos:prefLabel` | - | `label` | display name of a term - display only, claims keep names (D23) | `used for` |
| **Description** | `rdfs:comment`, `skos:definition` | comment of the declaration | first paragraph of the definition text | what a term means: tooltips, Wingman prompts | |
| **Look** | - | - | `label`, `color`, `icon` | how a term (and instances of a class) are shown | 📉 loss function |
| **Subject class**, **object class** ⚖ | ≈ domain, range: `rdfs:domain`, `rdfs:range` | - | `subject-class`, `object-class` | what a relationship should connect; a misfit is a warning (D24) | |
| **Transitive**, **symmetric** | `owl:TransitiveProperty`, `owl:SymmetricProperty` | - (query `VERB+`) | `transitive`, `symmetric` | queries follow chains / the relationship is its own reverse | LIKE is symmetric |
| **Template** ⚖ | SHACL shape; not an OWL restriction | shape, expectation, `EXPECTS` | `EXPECTS` | what instances of a class should have: fill-in rows and `mf/missing` | `objective-function EXPECTS direction` |
| **Datatype** | datatype, `rdfs:Datatype`, `xsd:*`; enum ≈ `owl:oneOf` | - | `datatype` | kind of attribute value: text, number, money, date, enum, color, emoji, class, ... | `enum` |
| **Open world** ⚖ | **not** the open-world assumption | use a vocabulary before you formalize it | - | any relationship, attribute or class can be typed; unknown ones are defined in the Ontology on save | |
| **Standard / generated term** | ≈ reserved vocabulary (`rdf:`, `owl:`) | ≈ standard verb | `TermOrigin` (`BUILTIN` / `SYSTEM`) | shipped with MindForger for your claims (can be redefined in the Ontology) / for the claims MindForger generates | `USES` / `mf/created` |

### Queries

| MindForger | RDF / OWL | CAVE | Code | Meaning | Example |
| --- | --- | --- | --- | --- | --- |
| **Competency question** | competency question | - | - | a question the semantic memory must answer, written before modeling; it maps to a query | "Which metrics are used for regression?" |
| **Query** | SPARQL `SELECT` | CAVE-Q query | CAVE-Q subset | asked in *Recall > Recall by Semantics* > *Query* (`Ctrl+Shift+Q`) | `?x IS objective-metric, ?x USED-FOR ml/regression-problems` |
| **Premise** | triple pattern, `FILTER` | pattern, filter | `Premise` | one condition of a query, joined by `,` | `?x HAS price` |
| **Hops** `+` `*` | property path | path | `hops` | follow a relationship repeatedly | `?x USES+ core` |
| **NOT** in a query | `FILTER NOT EXISTS` | - (`NOT` matches negated claims only) | negation as failure | no such fact is known - differs from the *Negation* claim | `NOT ?x HAS price` |

### Extraction rules and automation

MindForger specific: neither RDF / OWL nor CAVE has a counterpart, unless the meaning says so.

| MindForger | Code | Meaning | Example |
| --- | --- | --- | --- |
| **Anchor** | `children-are`, `children-claim` | a decision on a parent Note that classifies all its descendants | `children-are: loss-function` |
| **Exclusion** | `EXCLUDES` | a descendant an anchor does not classify | `EXCLUDES ml/root-square-mean` |
| **Header grammar** | `extract: headers` | headers like `RMSE: Root Mean Squared Error \| alias` give abbreviation, expansion, aliases | |
| **Shortcut Note** | `X >>>` | a Note (`mf/shortcut-note`) saying "described elsewhere": `SHORTCUT-TO` its target; `ALIAS` (≈ `owl:sameAs`) only if the name is the same; never an instance | `vLLM >>>` |
| **Link facts** | `mf/domain`, `mf/attachment`, `mf/broken-link` | what the links of a Note point to; `mf/domain` is a web domain, not `rdfs:domain` | `arxiv.org` |
| **Ask** | `SemanticSuggester::questionRequest` | a question in natural language; Wingman writes queries, MindForger runs them (D28) | "Which encoder language models do I know?" |
| **Wingman** | LLM provider | the (local or cloud) LLM that makes suggestions | Ollama `qwen3.5:2b` |
| **Review** | *View > Ontology > Suggestions* | accepting (fact) or rejecting (negation) suggestions | |

## Open naming decisions

The ⚖ rows: the vocabularies clash or one word has two meanings. *Proposal* is a starting point, nothing is decided;
a decision moves to the [naming rules](#naming-rules) and to the decision log of [SM_DESIGN.md](SM_DESIGN.md).

| # | Concept | MindForger today | RDF / OWL | CAVE | Problem | Proposal |
| --- | --- | --- | --- | --- | --- | --- |
| T1 | what claims are about | thing, free entity | individual, resource | entity | two words for one concept; in OWL 2 *entity* also covers classes and properties | keep **thing**; *free entity* → **free thing** |
| T2 | one statement | claim | statement, triple | claim | only a different word; *claim* fits confidence and rejection better | keep **claim** |
| T4 | attribute: type vs. claim | attribute for both | datatype property vs. its assertion | attribute vs. attribute claim | as relationship and relationship type (D58) | **attribute** = the term, **attribute claim** = the claim |
| T5 | kind of thing | class | class | type | *type* is taken by `mf-type/...` | keep **class** (= OWL) |
| T6 | the other direction | reverse | inverse | reverse | [SM_DESIGN.md](SM_DESIGN.md) mixes *reverse* and *inverse* | keep **reverse** (= CAVE), drop *inverse* from the docs |
| T7 | context, tag, confidence, comment | qualifiers | annotations | qualifiers | the CAVE book also calls `WHEN` / `UNLESS` / `VIA` / `BECAUSE` lines qualifiers | keep **qualifiers**; call those lines **qualifier claims** |
| T8 | what a relationship connects | subject class, object class | domain, range | - | RDFS domain and range *infer* the class of a thing, MindForger only *warns* | keep; do not say *domain / range* |
| T9 | what instances should have | template | SHACL shape | shape, expectation | an OWL restriction infers, a template checks | keep **template** |
| T10 | unknown words are allowed | open world | - | - | in OWL *open world* means "not stated ≠ false"; MindForger queries do the opposite (`NOT` = not known) | rename to **open vocabulary** |
