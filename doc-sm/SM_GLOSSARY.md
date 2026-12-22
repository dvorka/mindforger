# MindForger Semantic Memory: Glossary

One concept, one name. The **UI and the user documentation** use the words in the first column; **CAVE syntax,
`.cave` files and the code** use the CAVE / code names. Technical documents may use both, the UI never shows the
CAVE / code name when a UI name exists.

## Naming rules

| Say (UI, user docs) | Not | Because |
| --- | --- | --- |
| **semantic memory** | semantic layer | facts and concepts distilled from Notes (D21) |
| **relationship** | verb | a verb is CAVE grammar; the UI shows statements and their types |
| **attribute** | key, property | the UI column is *Attribute*, the CAVE name of its name is *key* |
| **to** (column), **target** (text) | object | "used for → Regression problems" reads naturally |
| **class**, **instance** | type, category | *type* is a MindForger Note type (`mf-type/...`) |
| **suggestion** | proposal, guess | CAVE convention `#suggested` |
| **Notebook**, **Note** | O, N, outline | O / N are abbreviations of the technical documents |

## Things and identity

| Term | CAVE / code | Meaning | Example |
| --- | --- | --- | --- |
| **Thing** | subject / object, `SemanticTarget` | anything claims are about: a Notebook, a Note, a free entity or a list item | *RMSE* |
| **Notebook**, **Note** | O, N, `Outline`, `Note` | MindForger documents; every Notebook and Note can have semantic memory | `ml.md`, *RMSE* |
| **Free entity** | foreign frame subject | a thing without its own Note, described in a `.cave` file | `person/alice` |
| **List item** | `SemanticItem` | a checkbox item that becomes a thing (Notebook `extract: list-items`) | `gift/lego-set` |
| **ID** | CAVE ID | short, human friendly, stable identifier of a thing (D2) | `ml`, `ml/rmse` |
| **Note ID** | `id:` metadata, `mf/id` | 4 Crockford Base32 characters in the Note metadata that keep the ID through renames (D1) | `y10` |
| **Sidecar** | `.cave` file | the semantic memory of a Notebook, next to its Markdown | `ml.md` → `ml.cave` |

## Statements

| Term | CAVE / code | Meaning | Example |
| --- | --- | --- | --- |
| **Claim** | claim, `CaveClaim` | one statement about a thing: an attribute or a relationship | |
| **Attribute** | `subject HAS key: value` | a claim giving a thing a value; *Attribute* is shown by its key's label | `price: 10000 CZK` |
| **Value** | value | what an attribute says; its editor depends on the datatype | `10000 CZK` |
| **Relationship** | `subject VERB object` | a claim connecting a thing to a target; its type is a CAVE verb, shown by its label | *RMSE* used for *Regression problems* |
| **To / target** | object | the thing a relationship points to | *Regression problems* |
| **Reverse relationship** | reverse verb | the same relationship seen from the target (in *Incoming*) | USED-FOR ↔ EMPLOYS |
| **Qualifiers** | `@context #tag @ 90% ; comment` | optional parts of a claim: context, tag, confidence, comment | `@src:invoice` |
| **Negation** | `NOT` | a claim that something is false - also what *Reject* stores | `IS NOT objective-metric` |
| **Custom** claim | persisted claim | written by the user (or accepted), stored in the sidecar, editable | |
| **Incoming** claim | reverse view | a claim of another thing whose target is this thing, shown w/ the reverse relationship | `LINKED-FROM`, `employs` |
| **System** claim | generated claim | computed from what MindForger knows (structure, tags, metadata), never stored | `IN ml`, `mf/created` |
| **Derived** claim | rule output | computed by extraction rules (anchors, header grammar, links, list items), never stored (D14) | `IS loss-function` |
| **Suggestion** | `#suggested` claim | proposed by Wingman, not a fact until accepted; rejected ones are never suggested again | `direction: lower-is-better` |
| **Fact** | `SemanticFact` | what queries see: custom, system and derived claims (suggestions only on request) | |

## Ontology

| Term | CAVE / code | Meaning | Example |
| --- | --- | --- | --- |
| **Ontology** | Ontology Notebook | the vocabulary: relationships, attributes and classes, one definition Note per term | `memory/ontology.md` |
| **Term** | `SemanticTerm` (`VerbTerm`, `AttributeTerm`, `ClassTerm`) | a relationship type, attribute or class | USED-FOR, `direction`, `loss-function` |
| **Definition** | definition frame `IS mf/verb \| mf/attribute \| mf/class` | the Note that defines a term: its text documents it, its attributes give its look | *Ontology / Relationships / USED-FOR* |
| **Label** | `label` | display name of a term - display only, claims keep names (D23) | `used for` |
| **Description** | first paragraph of the definition text | what a term means: tooltips, Wingman prompts | |
| **Look** | `label`, `color`, `icon` | how a term (and instances of a class) are shown | 📉 loss function |
| **Class** | `IS class`, `mf/class` | a kind of thing | `loss-function` |
| **Instance** | `X IS class` | a thing of a class (or of its sub classes) | *MSELoss* |
| **Sub class** | `extends`, `EXTENDS` | a special case of a class; its instances are instances of the parent too | `loss-function` extends `objective-function` |
| **Template** | `EXPECTS` | what instances of a class should have: fill-in rows and `mf/missing` | `objective-function EXPECTS direction` |
| **Datatype** | `datatype` | kind of attribute value: text, number, money, date, enum, color, emoji, class, ... | `enum` |
| **Open world** | - | any relationship, attribute or class can be typed; unknown ones are defined in the Ontology on save | |
| **Builtin / system term** | `TermOrigin` | shipped with MindForger (documented, not editable) / used by system claims only | `USES` / `mf/created` |

## Extraction rules and automation

| Term | CAVE / code | Meaning | Example |
| --- | --- | --- | --- |
| **Anchor** | `children-are`, `children-claim` | a decision on a parent Note that classifies all its descendants | `children-are: loss-function` |
| **Exclusion** | `EXCLUDES` | a descendant an anchor does not classify | `EXCLUDES ml/root-square-mean` |
| **Header grammar** | `extract: headers` | headers like `RMSE: Root Mean Squared Error \| alias` give abbreviation, expansion, aliases | |
| **Pointer Note** | `X >>>` | a Note saying "described elsewhere" - an alias, not an instance | `vLLM >>>` |
| **Link facts** | `mf/domain`, `mf/attachment`, `mf/broken-link` | what the links of a Note point to | `arxiv.org` |
| **Competency question** | - | a question the semantic memory must answer, written before modeling; it maps to a query | "Which metrics are used for regression?" |
| **Query** | CAVE-Q subset | asked in *Recall > Recall by Semantics* > *Query* (`Ctrl+Shift+Q`) | `?x IS objective-metric, ?x USED-FOR ml/regression-problems` |
| **Ask** | `SemanticSuggester::questionRequest` | a question in natural language; Wingman writes queries, MindForger runs them (D28) | "Which encoder language models do I know?" |
| **Wingman** | LLM provider | the (local or cloud) LLM that makes suggestions | Ollama `qwen3.5:2b` |
| **Review** | *Mind > Review Suggestions* | accepting (fact) or rejecting (negation) suggestions | |
