# MindForger @ CAVE: Compressed Atomic Verb Expressions <!-- Metadata: type: Outline; tags: semantic-web; created: 2026-12-17 07:55:42; reads: 1120; read: 2026-12-21 00:15:28; revision: 1118; modified: 2026-12-20 09:57:52; importance: 0/5; urgency: 0/5; -->
_"RDF vs. CAVE is like HTML vs. Markdown" -- dvorka_

_"RDF is to CAVE what W3C semantic-web plumbing is to a Git-friendly, append-only claim store." -- CC_

---

CAVE is a small plain-text language for **writing down what you know**, one claim per line, and a CLI tool that stores those claims and lets you **ask questions** across them. 

Resources:

* https://mirekrusin.com/cave/
    - home
* https://github.com/mirek/cave
    - GitHub
* https://mirekrusin.com/cave/cave-book.pdf
    - specification
# 🎯 Plan <!-- Metadata: type: Note; created: 2026-12-18 17:51:05; reads: 21; read: 2026-12-21 00:15:29; revision: 3; modified: 2026-12-18 17:51:18; -->

## Study CAVE <!-- Metadata: type: Note; tags: wip; created: 2026-12-18 17:51:46; reads: 21; read: 2026-12-21 00:15:29; revision: 3; modified: 2026-12-20 09:40:05; -->

## [design] extensiblity - new verb, taxonomy/scrum <!-- Metadata: type: Note; created: 2026-12-20 09:40:30; reads: 15; read: 2026-12-21 00:15:30; revision: 12; modified: 2026-12-20 09:45:10; -->
verb extensibility:

* auto creation of the verbs taxonomy
* manually specify:
    - color
    - inverse verb
    - hierarchy: ISA / EXTENDS / *

---

```
mf-o/my-o IS my-taxonomy/my-category

mf-o/my-o EXTENDS my-taxonomy/my-category

```

custom taxonomies:

* scrum
    - backlog > ready > wip > review > done
* review
    - draft > review > reviewed > done

taxonomy **mode**:

* closed
    - **cannot** be extended just by writing triplet
    - user MUST edit taxonomy O + have permission to edit it
* open
    - **can** be extended just by writing triplet
## Read Graph RAG book <!-- Metadata: type: Note; created: 2026-12-20 09:40:00; reads: 18; read: 2026-12-21 00:15:30; revision: 2; modified: 2026-12-20 09:40:00; -->

## FE mock @ MF <!-- Metadata: type: Note; created: 2026-12-18 17:51:31; reads: 28; read: 2026-12-21 00:15:31; revision: 3; modified: 2026-12-18 17:51:32; -->

## PEFT LLM for CAVE chat iface <!-- Metadata: type: Note; created: 2026-12-18 17:52:18; reads: 30; read: 2026-12-21 00:15:32; revision: 4; modified: 2026-12-18 21:02:49; -->
Cave: chat iface so that users don't have to write it, onto in context


## Manual embedding modelling <!-- Metadata: type: Note; tags: important,todo; created: 2026-12-20 08:56:33; reads: 21; read: 2026-12-21 00:15:32; revision: 15; modified: 2026-12-20 09:57:16; -->
Consider song:

* energy
* mood
* ...

... and create for it **vector in N-dimensional space**

Now think about representing as much as possible
using a number and create **vector** for O an N,
then use **cosine distance** to find it:

* created, modified, ...
* reads, writes, ...
* progress, ...

+

* title using sentence/word embeddings (reasonable dimension)

+

🟢 **calibration** of my dimensions vs. (matrojska) embeddings dimensions
so that my vectors are not too strong/weak

... will give reasonable vector search.

Ask LLM:

* how to embed in C++ really quick
* how to load embedding model really quick

🟢 finally store embedding as property in the semantic memory

and use it as 🟢 **proximity graph**


---

🙂🙂🙂

Fast embedding search:

* https://www.youtube.com/shorts/a9g1akCOVHo

---

🙂🙂🙂 math solid vectors merges:

Appending custom dimensions to a frozen text embedding works—**provided you control both coordinate scales and block energy**. If you just concatenate raw BPM (`128.0`) or one-hot genres onto a unit-normalized 768-d text vector, two failure modes immediately appear:

1. **Norm takeover (too strong):** A large scalar or dense block inflates the L2 norm so dot products/Euclidean distances measure BPM instead of semantics.
2. **Dimensional dilution (too weak):** A small block contributes almost nothing to cosine similarity, or it acts as 10–30 orthogonal dimensions fighting 768 correlated semantic dimensions (and if you re-normalize a Matryoshka slice afterward, the ratio shifts again).

---

    ### 1. The Calibration Recipe (Energy-Budgeted Concatenation)

Treat your final vector as a **block-weighted composition** rather than raw feature stuffing:

1. **Normalize each block independently first:**
* Text block: $\hat{\mathbf{e}}_{\text{text}} = \mathbf{e}_{\text{text}} / \Vert{}\mathbf{e}_{\text{text}}\Vert{}_2$ (plus **whitening/centering** if your text embeddings are anisotropic and sit in a narrow cone—otherwise cosine similarities all hover around `0.7–0.9`, making small custom blocks behave louder than expected).
* Metadata/audio block: standardize/map each feature to a bounded range, then L2-normalize the block $\hat{\mathbf{f}}_{\text{meta}} = \mathbf{f}_{\text{meta}} / \Vert{}\mathbf{f}_{\text{meta}}\Vert{}_2$.


2. **Set block energy weights ($\alpha, \beta$) by squared norm (for dot product / cosine):**

$$\mathbf{v} = \Big[\sqrt{w_{\text{text}}}\,\hat{\mathbf{e}}_{\text{text}} \;\Big\Vert{}\; \sqrt{w_{\text{meta}}}\,\hat{\mathbf{f}}_{\text{meta}}\Big], \qquad w_{\text{text}} + w_{\text{meta}} = 1$$



Why **square roots**? Because:

$$\mathbf{v}_1 \cdot \mathbf{v}_2 = w_{\text{text}}(\hat{\mathbf{e}}_1 \cdot \hat{\mathbf{e}}_2) + w_{\text{meta}}(\hat{\mathbf{f}}_1 \cdot \hat{\mathbf{f}}_2)$$



If you want metadata to account for ~20% of the similarity budget, set $w_{\text{meta}} \approx 0.20$ and scale the metadata block by $\sqrt{0.20}$—not $0.20$.
3. **Avoid raw concatenation inside Matryoshka prefix slices:** If you truncate `v[:k]`, your custom dimensions might get chopped off or over-weighted. Either keep custom/hybrid vectors in a **separate metadata/ANN index** (filtered or re-ranked) or append them **after** a dedicated projection/adapter layer.

---

    ### 2. Encoding Music Features Beyond the Song Title

For music, title text alone misses acoustic structure, periodicity, and listening context. Useful blocks to engineer:

* **Rhythm & Tempo (watch octave aliasing!):** Raw BPM has a classic trap: `85 BPM` half-time and `170 BPM` double-time feel closely related in DJ/workout playlists, yet linear distance treats them as far apart. Encode **log-tempo** or **cyclical/octave-folded tempo features** (e.g., $\log_2(\text{bpm}/120)$ plus harmonic/phase encodings).
* **Energy, Dynamics & Loudness:** Perceived energy, integrated loudness (LUFS), dynamic range/crest factor, spectral centroid/brightness, vocalness vs. instrumentalness.
* **Harmony & Key (circular geometry):** Pitch class / key should use a **circle-of-fifths** embedding (2D coordinates so adjacent harmonic keys are close) rather than arbitrary integers `0..11`, plus mode (major/minor).
* **Structure & Production Signals:** Duration, era/release year (scaled smoothly or as RBF/decade bins), subgenre/label/artist graph features, and **co-occurrence / playlist transition** signals (which tracks actually follow each other).
* **Context & Personal Taste:** Time-of-day/activity affinity (e.g., focus vs. high-output intervals) or collaborative/session embeddings.

---

    ### 3. How to Calibrate $\alpha / \beta$ Empirically (Not by Guessing)

* **Variance / Similarity-Contribution Audit:** On a sample of pairs, compute the distribution of $\hat{\mathbf{e}}_1 \cdot \hat{\mathbf{e}}_2$ vs. $\hat{\mathbf{f}}_1 \cdot \hat{\mathbf{f}}_2$. Match their **spread (standard deviation)**, not just their raw magnitude—a block with $\text{std} = 0.02$ barely moves rankings even if its mean is `0.8`.
* **Supervised / Contrastive Calibration (Best When You Have Labels):** Freeze the text encoder and train a tiny **projection/gating head** (or metric-learning weights) with InfoNCE / triplet loss on *your* actual notion of similarity (e.g., "good next-track transition" or "same workout vibe").
* **Two-Stage Retrieval + Rerank Alternative:** Often cleaner than forcing everything into one vector: retrieve candidates with dense text/audio embeddings (or Matryoshka prefixes), then score/rerank with explicit BPM/key/energy tolerances and calibrated similarity terms.

---

embedding range:

0-1; -1,1; -inf,inf 

depending on the embedding and its training

```
import numpy as np

def inspect_embeddings(emb: np.ndarray) -> dict:
    norms = np.linalg.norm(emb, axis=-1)
    return {
        "shape": emb.shape,
        "min": float(emb.min()),
        "max": float(emb.max()),
        "mean": float(emb.mean()),
        "std": float(emb.std()),
        "p01_p99": [float(x) for x in np.percentile(emb, [1, 99])],
        "norm_mean": float(norms.mean()),
        "norm_min_max": [float(norms.min()), float(norms.max())],
    }
```

### [dllm] train OWN embedding <!-- Metadata: type: Note; created: 2026-12-20 09:57:45; reads: 8; read: 2026-12-21 00:15:32; revision: 4; modified: 2026-12-20 09:57:52; -->

# Examples demonstrating value <!-- Metadata: type: Note; tags: value; created: 2026-12-17 07:55:42; reads: 38; read: 2026-12-21 00:15:32; revision: 2; modified: 2026-12-18 09:10:41; -->

## [example] sport gear <!-- Metadata: type: Note; created: 2026-12-18 09:11:14; reads: 38; read: 2026-12-21 00:15:32; revision: 2; modified: 2026-12-18 09:11:14; -->

## [example] ML <!-- Metadata: type: Note; tags: wip; created: 2026-12-18 09:11:08; reads: 115; read: 2026-12-21 00:15:33; revision: 98; modified: 2026-12-20 07:39:42; -->
```
; classification
mf-o/ml IS notebook   ; can repeat; MF scope or not?
mf-o/ml IS action / conclusion / experince / fact ... / task

; tabs - different from CAVE, non-compact
mf-o/ml HAS
  tag: ai   ; can repeat
  tag: ml

; inheritance
mf-o/ml EXTENDS mf-o/ai   ; another O on shelf

; structure: shelves and Os 
mf-o/ml ON-SHELF mf-s/ai    ; mf-s is shelves scope; verb taxonomy: IN > ON-SHELF
mf-o/ml PREVIOUS mf-o/...   ; next O on shelf
mf-o/ml NEXT mf-o/...
mf-o/ml CHILD-OF mf-o/...   ; parent O on shelf
mf-o/ml PARENT-OF mf/...    ; parent O of other Os on shelf

;
; metadata - auto generated
;

mf-o/ml HAS
  file-path: memory/ai/mf.md     ; need to decide about VERB scope
  mf/file-path: memory/ai/mf.md
  id/c: y40                     ; ? keep or remove ?
  id/uuid: ...
  
  display-name: "ML: Machine Learning | Strojové učení"
  name: "Machine Learning"
  abbrebiation: "ML"         ; can repeat
  synonym: "Strojové učení"  ; can repeat

  created: 2026-12-20 06:43
  last-modified: 2026-12-20 06:43
  last-read: 2026-12-20 06:43
  reads: 10
  writes: 10
  done: true
  deadline: 2026-12-20 06:43
  progress: 12%

  description-length: 123     ; to find empty O descriptions

;
; description - O has description like N
;

; entities - NER
mf-o/ml HAS-ENTITY mf-e/...   ; mf-e is entity scope ??? mf-n/* to be entities, right? but will ALL have N?

; relationships - extracted from description
mf-o/ml REL mf-o/...   ; this shoul have better type even if extracted

; attachments
mf-o/ml HAS
  attachment: https://wikipedia.org/ai

; notes - auto generated
mf-o/ml HAS-NOTE mf-n/ml---note-name-001
; ...
mf-o/ml HAS-NOTE mf-n/ml---note-name-123

; notes - root notes in O
mf-o/ml HAS-CHILD-NOTE mf-n/ml---note-name-001

;
; ;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
;    all above is HIDDEN by default
; ;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
;

;
; CUSTOM - added by user - most useful
;

mf-o/ml DEPRECATES mf-o/...
mf-o/ml REPLACES mf-o/...

mf-o/ml IS-CHEAPER-THAN mf-o/...
mf-o/ml IS-MORE-EXPENSIVE-THAN mf-o/...

mf-o/ml HAS
  cost: 0 CZK                   ; thing mountain bike
  owned-since: 2026-12-20 06:43
  

```

### [example] objective metrics <!-- Metadata: type: Note; tags: skip; created: 2026-12-20 06:27:53; reads: 39; read: 2026-12-21 00:15:33; revision: 3; modified: 2026-12-20 07:11:41; -->

#### [example] RMSE <!-- Metadata: type: Note; tags: wip; created: 2026-12-20 06:27:34; reads: 74; read: 2026-12-21 00:15:33; revision: 67; modified: 2026-12-20 09:40:50; -->
N semantic data can have **only** predicates where N is subject

* does ^ make sense? it's good for structure,
  but it would require every VERB to have inverse
  declared in MF verb taxonomy

```
; classification
mf-n/ml---rmse-001 IS note   ; human friendly unique name is CHALLENGE
mf-n/ml---rmse-001 IS action / conclusion / experince / fact ... / task

; tabs - different from CAVE, non-compact
mf-n/ml---rmse-001 HAS
  tag: regression
  tag: best

; inheritance
mf-n/ml---rmse-001 EXTENDS mf-n/ml---scorers-001

; structure: shelves and Os 
mf-n/ml---rmse-001 IN mf-o/ml            ; this is N of an O
mf-n/ml---rmse-001 PREVIOUS mf-n/ml---r2 ; previous N
mf-n/ml---rmse-001 NEXT mf-n/ml---mae    ; next N
mf-n/ml---rmse-001 CHILD-OF mf-o/ml---scorers   ; parent N
; mf-n/ml---rmse-001 PARENT-OF mf/...    ; N/A

;
; metadata - auto generated
;

mf-n/ml---rmse-001 HAS
  file-path: memory/ai/mf.md     ; need to decide about VERB scope
  id/note: #rmse-001             ; ID unique within this O
  anchor: #rmse                  ; HTML anchor in links/GH/*
  id: 001                        ; ID section of the N ID
  
  display-name: "RMSE: Root Mean Squared Error"
  name: "Root Mean Squared Error"
  abbrebiation: "RMSE"         ; can repeat
  synonym: "..."  ; can repeat
  brief: "... max 80 chars brief description..."

  created: 2026-12-20 06:43
  last-modified: 2026-12-20 06:43
  last-read: 2026-12-20 06:43
  reads: 10
  writes: 10
  done: true
  deadline: 2026-12-20 06:43
  progress: 12%

  description-length: 123     ; to find empty N descriptions

;
; human in the loop - review process
;

mf-n/ml---rmse-001 HAS
  version: 1.0.0
  owner: person/martin-dvorak
  lifecycle-status: APPROVED
  approver: person/martin-dvorak

;
; description - O has description like N
;

; entities - NER - [scope]/[entity] - per scope taxonomies
mf-n/ml---rmse-001 HAS-ENTITY mf-e/...   ; mf-e is entity scope

; relationships - extracted from description
mf-o/ml REL mf-o/...   ; this shoul have better type even if extracted

; attachments
mf-o/ml HAS
  attachment: https://wikipedia.org/ai

; notes - auto generated
mf-o/ml HAS-NOTE mf-n/ml---note-name-001
; ...
mf-o/ml HAS-NOTE mf-n/ml---note-name-123

; notes - root notes in O
mf-o/ml HAS-CHILD-NOTE mf-n/ml---note-name-001

;
; ;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
;    all above is HIDDEN by default
; ;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
;

;
; CUSTOM - added by user - most useful
;

mf-o/ml DEPRECATES mf-o/...
mf-o/ml REPLACES mf-o/...

mf-o/ml IS-CHEAPER-THAN mf-o/...
mf-o/ml IS-MORE-EXPENSIVE-THAN mf-o/...

mf-o/ml HAS
  cost: 0 CZK                   ; thing mountain bike
  owned-since: 2026-12-20 06:43
  

```


#### [example] RMSE >>> <!-- Metadata: type: Note; tags: todo; created: 2026-12-20 07:18:41; reads: 25; read: 2026-12-21 00:15:33; revision: 3; modified: 2026-12-20 07:18:53; -->

### [example] OKF .yaml inspiration <!-- Metadata: type: Note; created: 2026-12-20 07:46:46; reads: 12; read: 2026-12-21 00:15:33; revision: 3; modified: 2026-12-20 07:46:59; -->
```
id: opp.price_dispersion_leakage.v1
type: opportunity_rule
scope: global
visibility: server_ip
lifecycle_status: approved
version: 1.0.0
owner: pricing-strategy-group
requires_roles:
  - transaction_line_id
  - product_id
  - customer_id
  - invoice_price
  - list_price
  - unit_cost
applies_when:
  - min_transactions: 500
  - within_price_band_or_tier: true
thresholds:
  price_spread_ratio_warn: 0.25
  margin_erosion_bps_warn: 150
evidence:
  - ref: baseline-benchmark-b2b-industrial-2025
    note: High price variance within comparable customer/product cohorts frequently signals ad-hoc discounting or unmonitored rebates.

---

## Summary
Identify cohorts (same product/segment or similar order profile) where realized prices vary widely without clear volume, cost, or contract justification.

## Check Logic (Conceptual)
1. Group comparable transactions and compute realized unit price and pocket/net margin.
2. Flag cohorts exceeding `price_spread_ratio_warn` or `margin_erosion_bps_warn`.
3. Quantify revenue/margin uplift potential under disciplined band/rebate bounds.

## Caveats & When Not to Trigger
- Do not treat legitimate one-off clearance, distressed inventory, or contractually locked multi-year terms as an opportunity without flagging contract constraints first.
- Never extrapolate linear elasticity far outside observed historical price points.
```


## [example] web app <!-- Metadata: type: Note; created: 2026-12-18 09:10:54; reads: 45; read: 2026-12-21 00:15:34; revision: 13; modified: 2026-12-18 09:34:36; -->
Model:

```cave
;
; which package uses which
;

web USES ui
web USES api-client

core HAS
  version: 2.7.0
  mantainer: Bob @src:standup @ 60%
```

Query:

```cave
?p USES+ core

?p = api-client
?p = docs
?p = ui
?p = web
```

My visualization:

* web
    - USES
        - ui
        - API client


## [example] family <!-- Metadata: type: Note; created: 2026-12-18 09:11:02; reads: 35; read: 2026-12-21 00:15:34; revision: 6; modified: 2026-12-18 16:28:05; -->
Ontology:

```
; Grandma Maria's 90th birthday — family history notes, caved 2026-07-04

PARENT-OF IS verb ; X is a parent of Y
PARENT-OF REVERSE CHILD-OF
```

Model:

```
helena/father PARENT-OF helena
helena PARENT-OF jan
jan PARENT-OF maria
maria PARENT-OF anna
anna PARENT-OF me

jan HAS birthplace: Kraków @src:maria
jan HAS birth-year: 1932 @src:maria @ 70%
jan HAS birth-year: 1931 @src:cousin @ 40%

helena HAS occupation: baker @loc:long-street
helena/father IS war-1920-veteran @ 60% ; family lore, no papers

piotr/branch IS related-family @src:dna-test @ 88%
```
# MindForger @ CAVE <!-- Metadata: type: Note; created: 2026-12-18 16:39:28; reads: 32; read: 2026-12-21 00:15:34; revision: 2; modified: 2026-12-18 16:39:29; -->

## [m2cave] human friendly IDs/URIs/UUIDs <!-- Metadata: type: Note; created: 2026-12-19 08:05:05; reads: 102; read: 2026-12-21 00:15:34; revision: 90; modified: 2026-12-19 09:04:18; -->
```
; outline
my-outline--y40 IS mf/outline
my-outline--y40 HAS
  mf/display-name: "My outline"
  mf/path: file:///i-am-ugly/filepath/to/some/my.md
  mf/id: y40
  
; note
my-outline--y40/my-note-y10 IS mf/note
my-outline--y40/my-note-y10 HAS
  mf/display-name: "My note"
  mf/id: y10
```

---

Goal - make O and N IDs:

* **stable**
    - do not change w/ N rename
    - do not change w/ O rename
* **human friendly**
    - CAVE beauty is in ability to write it manually,
      therefore IDs should be short and nice
    - MindForger to support IDs renaming @ semantic memory
      (simple ID refactoring which should be simple)

Problems:

* **Os** has stable ID, but it is file path in the memory
    - 🟢
        - files cannot be renamed/moved by MindForger app,
          which makes ugly O IDs stable
    - Solution: define nice CAVE ID and put ugliness
      to properties
* **Ns** do 🔴 NOT have stable IDs
    - 🔴
        - N ID is generated from the N name
        - 🔴 if user **renames** N in MF,
          then all links to it are broken
        - 🔴 N names **can clash** within the same O,
          MF does not check whether N name (displa name)
          is unique

Examples of MindForger links problems:

* [[eLLMStudio] BHR dvorka-20260313/bhr change Summary](ELLMS_BHR_CHANGES_20260313.md)
* [MAE: Mean absolute error](ai/ML.md#mae--mean-absolute-error) 2x

Proposal:

* O: `My outline`
    - my-outline--y40 IS mf/outline   ; defines **NEW** instance ID in CAVE
        - HAS mf/display-name: "My outline"
        - HAS mf/path: file:///i-am-ugly/filepath/to/some/my.md
        - HAS mf/id: y40   ; Crockford Base 32
* Ns in O:
    - my-outline--y40/my-note-y10 IS mf/note   ; defines **NEW** instance ID in CAVE
        - 🟢 HAS mf/display-name: "My note"  ; solves rename > rename detected by MF and updated here
        - 🟢 HAS mf/id: y10   ; Crockford Base 32  ; use here in CAVE to distinguish Ns apart lines
        - 🟢 HAS mf/line: 254 ; solves clash of multiple Ns w/ the same name
* **solution**:
    - 🟢 mapping of MF IDs is from CAVE attributes to CAVE IDs
        - CAVE attribute is used to lookup MindForger O or N ID,
          which gives CAVE ID ~ declaration
    - 🟢 CAVE representation of MF Os / Ns is automatically
      generated for **NEW** or **MODIFIED** O/N
        - MF CAVE generator detects N collisions and adds Crockford ID
        - in other words, Crockford is used ONLY to solve conflicts
            - Crockford base 32 suffix
            - separated by -- in ID
            - **human** can remember it as it is short and encodes 1.000.000s
    - 🟢 user CAN edit / change existing CAVE IDs
        - once semantic CAVE data are generated, saved in MF,
          user can edit them and change e.g. CAVE name of O and N
        - MindForger will take care of renaming IDs through whole 
          semantic memory

---

🟠🟠🟠 shorten text below

**Base62** (ASCII `0-9`, `A-Z`, `a-z`) turns `1,000,000` into **`4c92`** — just **4 characters**.

If you want to avoid mixed-case collisions (case-insensitive DBs, emails, humans typing them), **Crockford Base32** turns `1,000,000` into **`0Y40`** or **`Y40`** — **3–4 characters**.

    ### How `1,000,000` looks across encodings

| Encoding | Alphabet | `1,000,000` | Length | Notes |
| --- | --- | --- | --- | --- |
| **Base62** | `0-9A-Za-z` | `4c92` | 4 | Shortest pure ASCII alphanumeric |
| **Base58** | No `0, O, I, l` | `5TPo` | 4 | Fewer look-alike typos |
| **Crockford Base32** | Case-insensitive, no `I, L, O, U` | `Y40` | 3 | Safe for case-insensitive systems |
| **Hex** | `0-9a-f` | `f4240` | 5 | Baseline |

    ### The catch (why short IDs are usually integers in disguise)

A 4-character Base62 string only has $62^4 \approx 14.7\text{ million}$ possible values — and with random generation, collisions start showing up around a few thousand IDs (birthday paradox).

So "short IDs" in practice usually means one of two patterns:

1. **Encode a sequential/Snowflake integer** (e.g., DB auto-increment or sharded ID) with Base62/Base32 — zero collisions, tiny strings.
2. **Add a prefix** (Stripe-style, like `cus_4c92`) so IDs stay short *and* self-documenting.

---

Encoding your integer sequence with **Base62** (for shortest strings) or **Crockford Base32** (for typo/case safety) solves this cleanly—with one important twist: **raw sequential IDs leak volume and look predictable**.

If you want short, human-friendly IDs backed by an integer sequence:

1. **Encode the integer in Base62 or Crockford Base32**
* `1,000,000` becomes `4c92` (Base62) or `Y40` (Crockford Base32).
* Zero collisions because the underlying sequence is unique.


2. **Obfuscate the sequence (optional, if you don't want guessable IDs)**
* Use a **format-preserving bijection** (like a small Feistel cipher or **Hashids** / **Sqids**) to map `1, 2, 3...` → scrambled short tokens of the same length.
* Keep the mapping deterministic so you can decode back to the integer.


3. **Add a short entity prefix**
* `ord_4c92`, `inv_Y40` — users immediately know *what* they're reading without memorizing a raw number.



    ### Watch-outs with sequential short IDs

* **Enumeration / scraping:** Sequential Base62 lets outsiders guess `4c93` is the next order. If privacy matters, scramble with a keyed bijection/Sqids or add a short check digit.
* **Profanity / accidental words:** Short random-looking or scrambled codes can spell awkward words; filtering or using an unambiguous alphabet helps.
* **Case sensitivity:** Mixed-case Base62 is shortest, but normalize input (or pick Crockford Base32) if users read codes aloud or type them on mobile.
## [mf2cave] MF tags in CAVE <!-- Metadata: type: Note; created: 2026-12-19 09:05:23; reads: 11; read: 2026-12-21 00:15:34; revision: 4; modified: 2026-12-19 09:05:38; -->
Can be appended to the entity definition:

```
note/intro-friends IS note #pkm #status:draft #topic:friends
```
## [mf2cave] ontology <!-- Metadata: type: Note; created: 2026-12-19 08:03:18; reads: 24; read: 2026-12-21 00:15:35; revision: 9; modified: 2026-12-19 08:28:54; -->
MindForger ontology:

* verbs + categories + 
  taxonomies of categories +
  taxonomies of verbs
* ontology organized into MindForger **shelf**:
    - Ontology | MindForger Ontology

MindForber **atop CAVE** - 🔴 is it worth it?

* taxonomy of attributes:
    - mf/id ... instead of mf-id in cave
    - **why**? I want to codify well know properties and their semantic attributes


### [mf2cave] class taxonomy <!-- Metadata: type: Note; created: 2026-12-18 17:54:52; reads: 42; read: 2026-12-21 00:15:35; revision: 15; modified: 2026-12-19 08:03:21; -->
**Taxonomy**:

* metric > objective metric > regression metric

```
metric IS type ; evaluation or training quantity
objective-metric EXTENDS metric
regression-metric EXTENDS objective-metric
```

**Use** of class taxonomy to classify instances:

```
metric/mae IS regression-metric
  metric/mae HAS direction: lower-is-better
metric/rmse IS regression-metric
metric/r2 IS regression-metric
  metric/r2 HAS symbol: "R²"
```

**Query**:

```
; get regression metrics
?m IS regression-metric

; all metrics in metric sub-tree
?type EXTENDS* metric, ?m IS ?type
```

---

🟢 CAVE vs. OWL

* **`EXTENDS`** ≈ class hierarchy / subclassing (like `rdfs:subClassOf` in OWL): `regression-metric EXTENDS objective-metric`
* **`IS`** ≈ type membership (like `rdf:type` / individual-of-class in OWL): `metric/mae IS regression-metric`

    ### Where the OWL Analogy Stops

CAVE is intentionally much lighter than OWL—it’s a plain-text claim graph and store, not a full description-logic reasoner:

* **No heavy axioms by default:** You don’t get OWL-style equivalence classes, disjointness proofs, property chains, or open-world/closed-world tableaux inside the core claim language.
* **Traversal is explicit:** Hierarchy widening happens through queries (such as `EXTENDS+`) and `EXPECTS` shape checks, rather than automatic materialization of every inferred class.
* **Rules & formal solvers are separate layers:** When you want more than hierarchy widening, you use `cave derive` rules (`=>`) for claim-level conclusions, or the optional formal reasoning layer (`@cavelang/scenario` / `@cavelang/solver` / Z3) for bounded constraint/optimization problems.
* **Disjointness/negation is pragmatic:** You can record negative claims (`NOT`) or retract (`@ 0%`), and `ALIAS` handles name equivalence at read time without rewriting rows.

If you’re coming from OWL, the best mental shift is: use `EXTENDS` + `IS` for the taxonomy and `EXPECTS` for lightweight structural checks, and keep heavy logical constraints in rules or an external solver rather than trying to encode OWL semantics into verbs.

### [mf2cave] verb taxonomy <!-- Metadata: type: Note; created: 2026-12-18 17:54:52; reads: 38; read: 2026-12-21 00:15:35; revision: 12; modified: 2026-12-19 09:10:18; -->
OWL analogy of:

```rdf
:hasCreator rdfs:subPropertyOf :hasContributor .
:hasAuthor  rdfs:subPropertyOf :hasCreator .
```

is:

**Taxonomy**:

* MF O
* tag: #system to hide system verbs
* custom defined (by me)
* NOT understood by CAVE in inferences,
  but I don't need it

```
HAS-CONTRIBUTOR IS verb ; X contributed to Y
HAS-CREATOR IS verb ; X created Y
HAS-CREATOR HAS 
  subproperty-of: HAS-CONTRIBUTOR
  color/fg: #ff0000
  color/bg: #ffffff
HAS-CREATOR LIKE HAS-CONTRIBUTOR

HAS-AUTHOR IS verb ; X authored Y
  HAS-AUTHOR HAS subproperty-of: HAS-CREATOR
HAS-AUTHOR LIKE HAS-CREATOR
```

**Use** of class taxonomy to classify instances:

```
```

**Query**:

```
```

---

🔴 In CAVE, there is no built-in verb hierarchy (no OWL rdfs:subPropertyOf / sub-property inference) in the query engine or store. Verbs are flat relation names with lifecycle declarations—declaring a new verb (SUPPLIES IS verb), giving it a reverse reading (SUPPLIES REVERSE SUPPLIED-BY), and evolving its spelling (OLD-VERB RENAMED-TO NEW-VERB).


### [mf2cave] attributes taxonomy <!-- Metadata: type: Note; created: 2026-12-19 08:41:11; reads: 14; read: 2026-12-21 00:15:35; revision: 7; modified: 2026-12-19 09:11:20; -->
I have a question regarding scoped attributes - are they valid construct of CAVE or they are intentionally not supported to make things simple. For instances:

```
notebooks/my-notebook HAS 
  id/crockford-base32: y40
  id/uuid: 1d9ee69e-c631-4702-bb7d-a34831018b2f
```

I didn't find any example in the CAVE book, however, for me it would be convenient to semantically describe not just types, verbs, but also attributes in the ontology I'm building.

```
id/crockford-base-32 IS property
id/crockford-base-32 EXTENDS id
id/crockford-base-32 HAS
  algorithm: crockford-base-32
  datatype: string
  color/fg: #ff0000
  color/bg: #ffffff
```


## [mf2cave] Os and Ns mapping <!-- Metadata: type: Note; created: 2026-12-18 16:39:37; reads: 28; read: 2026-12-21 00:15:35; revision: 6; modified: 2026-12-18 17:52:54; -->
N mapping:

* CAVE accepts only nice and simple names
* attributes can serve as **bridge** between CAVE and MindForger spaces

```
note/intro-friends IS note
note/intro-friends HAS title: "My Introduction to friends"
note/intro-friends HAS path: `file:///home/dvorka/my.md`
note/intro-friends MENTIONS person/alice @src:notes/my.md#L12
```
## [mf2cave] compact CAVE syntax <!-- Metadata: type: Note; created: 2026-12-19 09:13:03; reads: 15; read: 2026-12-21 00:15:35; revision: 5; modified: 2026-12-19 09:14:12; -->
```
a IS 
  type/a
  type/b
a HAS
  property-a: 1
  property-b: 2
  property-c: 3
a VERB_1
  b
  c
  d
```
# Terminology <!-- Metadata: type: Note; created: 2026-12-18 09:11:48; reads: 32; read: 2026-12-21 00:15:36; revision: 2; modified: 2026-12-18 09:11:48; -->

## Chains <!-- Metadata: type: Note; created: 2026-12-18 09:13:00; reads: 22; read: 2026-12-21 00:15:36; revision: 5; modified: 2026-12-18 09:13:02; -->

## Reverse <!-- Metadata: type: Note; created: 2026-12-18 09:13:17; reads: 20; read: 2026-12-21 00:15:36; revision: 2; modified: 2026-12-18 09:13:17; -->

## Where <!-- Metadata: type: Note; created: 2026-12-18 09:13:19; reads: 18; read: 2026-12-21 00:15:36; revision: 2; modified: 2026-12-18 09:13:20; -->

## Doubt <!-- Metadata: type: Note; created: 2026-12-18 09:13:23; reads: 18; read: 2026-12-21 00:15:36; revision: 2; modified: 2026-12-18 09:13:23; -->

## Fusion <!-- Metadata: type: Note; created: 2026-12-18 09:13:26; reads: 18; read: 2026-12-21 00:15:36; revision: 2; modified: 2026-12-18 09:13:26; -->

## History <!-- Metadata: type: Note; created: 2026-12-18 09:13:28; reads: 18; read: 2026-12-21 00:15:37; revision: 2; modified: 2026-12-18 09:13:29; -->

## Time <!-- Metadata: type: Note; created: 2026-12-18 09:13:31; reads: 18; read: 2026-12-21 00:15:37; revision: 2; modified: 2026-12-18 09:13:31; -->

## Shapes <!-- Metadata: type: Note; created: 2026-12-18 09:13:34; reads: 18; read: 2026-12-21 00:15:37; revision: 2; modified: 2026-12-18 09:13:34; -->

## Rules <!-- Metadata: type: Note; created: 2026-12-18 09:13:37; reads: 20; read: 2026-12-21 00:15:37; revision: 2; modified: 2026-12-18 09:13:37; -->

## Guards <!-- Metadata: type: Note; created: 2026-12-18 09:13:40; reads: 18; read: 2026-12-21 00:15:37; revision: 2; modified: 2026-12-18 09:13:41; -->

## React <!-- Metadata: type: Note; created: 2026-12-18 09:13:44; reads: 18; read: 2026-12-21 00:15:37; revision: 2; modified: 2026-12-18 09:13:44; -->

## Solve <!-- Metadata: type: Note; created: 2026-12-18 09:13:46; reads: 18; read: 2026-12-21 00:15:38; revision: 2; modified: 2026-12-18 09:13:46; -->

# Abstractions <!-- Metadata: type: Note; created: 2026-12-18 09:11:53; reads: 18; read: 2026-12-21 00:15:38; revision: 2; modified: 2026-12-18 09:11:53; -->

## [cave] format <!-- Metadata: type: Note; created: 2026-12-18 16:30:03; reads: 12; read: 2026-12-21 00:15:38; revision: 5; modified: 2026-12-18 16:30:19; -->
```
subject VERB object +/- delta @context #tag @ 90% ! ; comment
│ │ │ │ │ │ │ │ │
│ │ │ │ │ │ │ │ └ persisted prose
│ │ │ │ │ │ │ └ importance marker
│ │ │ │ │ │ └ claim confidence
│ │ │ │ │ └ tag: flat #tag or scoped #key:value
│ │ │ │ └ scope, location, time, or source
│ │ │ └ value uncertainty (Chapter 5)
│ │ └ the object, or attribute: value
│ └ relationship (UPPERCASE)
└ the subject
```


## [cave] comments <!-- Metadata: type: Note; created: 2026-12-18 09:15:18; reads: 18; read: 2026-12-21 00:15:38; revision: 2; modified: 2026-12-18 09:15:22; -->

## [cave] ontology <!-- Metadata: type: Note; created: 2026-12-18 09:12:30; reads: 22; read: 2026-12-21 00:15:38; revision: 2; modified: 2026-12-18 09:12:30; -->

### [cave] vocabulary <!-- Metadata: type: Note; created: 2026-12-18 09:12:11; reads: 20; read: 2026-12-21 00:15:39; revision: 3; modified: 2026-12-18 09:12:31; -->

### [cave] verbs <!-- Metadata: type: Note; created: 2026-12-18 09:12:42; reads: 20; read: 2026-12-21 00:15:39; revision: 10; modified: 2026-12-18 16:29:17; -->
Hints:

* verbs are in **upper case**

**New** verb declaration:

```
SUPPLIES IS verb ; introducing new verb SUPPLIES
```

**Inverse** verb declaration:

```
SUPPLIES REVERSE SUPPLIED-BY
```
#### ALIAS <!-- Metadata: type: Note; created: 2026-12-18 18:00:15; reads: 9; read: 2026-12-21 00:15:39; revision: 4; modified: 2026-12-18 18:06:04; -->
In CAVE, LIKE is a standard verb (in the identity and taxonomy family) used to say that two things are similar but distinct, as opposed to ALIAS (which means the same entity under another name).
#### AFFECTS <!-- Metadata: type: Note; created: 2026-12-18 16:25:44; reads: 12; read: 2026-12-21 00:15:39; revision: 2; modified: 2026-12-18 16:25:45; -->

#### EXPECTS <!-- Metadata: type: Note; created: 2026-12-18 16:25:23; reads: 10; read: 2026-12-21 00:15:39; revision: 2; modified: 2026-12-18 16:25:23; -->

#### HAS <!-- Metadata: type: Note; created: 2026-12-18 16:24:23; reads: 24; read: 2026-12-21 00:15:40; revision: 2; modified: 2026-12-18 16:24:23; -->

#### IS <!-- Metadata: type: Note; created: 2026-12-18 16:24:36; reads: 20; read: 2026-12-21 00:15:40; revision: 2; modified: 2026-12-18 16:24:36; -->

#### LIKE <!-- Metadata: type: Note; created: 2026-12-18 18:05:23; reads: 9; read: 2026-12-21 00:15:40; revision: 3; modified: 2026-12-18 18:06:00; -->
In CAVE, LIKE is a standard verb (in the identity and taxonomy family) used to say that two things are similar but distinct, as opposed to ALIAS (which means the same entity under another name).
#### NOT <!-- Metadata: type: Note; created: 2026-12-18 16:29:20; reads: 18; read: 2026-12-21 00:15:40; revision: 2; modified: 2026-12-18 16:29:20; -->

#### PARENT-OF <!-- Metadata: type: Note; created: 2026-12-18 16:24:45; reads: 16; read: 2026-12-21 00:15:40; revision: 2; modified: 2026-12-18 16:24:45; -->

#### RENAMED-TO <!-- Metadata: type: Note; created: 2026-12-18 18:02:22; reads: 8; read: 2026-12-21 00:15:41; revision: 2; modified: 2026-12-18 18:02:23; -->

#### REVERSE <!-- Metadata: type: Note; created: 2026-12-18 16:24:40; reads: 24; read: 2026-12-21 00:15:41; revision: 2; modified: 2026-12-18 16:24:40; -->

#### USES <!-- Metadata: type: Note; created: 2026-12-18 16:24:19; reads: 16; read: 2026-12-21 00:15:41; revision: 3; modified: 2026-12-18 16:24:20; -->

### [cave] taxonomy <!-- Metadata: type: Note; created: 2026-12-18 09:11:59; reads: 21; read: 2026-12-21 00:15:41; revision: 5; modified: 2026-12-18 09:12:32; -->

# Semantics terminology <!-- Metadata: type: Note; created: 2026-12-20 07:55:26; reads: 6; read: 2026-12-21 00:15:41; revision: 2; modified: 2026-12-20 07:55:26; -->

## IRI: Internationalized Resource Identifier <!-- Metadata: type: Note; created: 2026-12-20 07:55:48; reads: 14; read: 2026-12-21 00:15:41; revision: 11; modified: 2026-12-20 07:59:35; -->
```
URI    ... ASCII only
  IRI  ... any characters
    URN
URL    ... locator > RETRIEVAL 🙂
```

An **IRI** is a globally unique string identifier (generalizing a URI) that can use **Unicode characters** (diacritics, non-Latin scripts, etc., unlike classic ASCII-only URIs). In the Semantic Web and RDF, IRIs are the primary way to **name things unambiguously**—classes, properties, concepts, documents, or entities—so two graphs or agents can refer to the exact same thing without relying on local filenames or ambiguous words.

* **URI vs. IRI:** Every URI is a valid IRI; IRIs simply allow internationalized characters (e.g., `[https://example.org/pojem/dvořák](https://example.org/pojem/dvořák)` or `[https://mindforger.org/vocab#is_a](https://mindforger.org/vocab#is_a)`).
* **Locator vs. Identifier:** An IRI does **not** have to resolve over HTTP to a live webpage. In RDF, `https://...` or `urn:...` is often used purely as a **stable name**, not a network download address.
* **Practical note:** Keep IRIs **opaque or versioned** if you care about refactoring—putting mutable titles or folder paths inside an IRI breaks identity the moment you rename or move a note.

---

A **URN** (Uniform Resource Name) is a **persistent, location-independent identifier** that fits *inside* the URI/IRI hierarchy—not a separate third track beside URLs.

Your mental model is already close; the clean way to place all four is:

| Identifier | Primary Role | Character Set | Example |
| --- | --- | --- | --- |
| **URI** | Abstract superset: identifies a resource (by name *or* location) | ASCII only | `[https://example.org/x](https://example.org/x)`, `urn:isbn:9780140449136` |
| **IRI** | URI generalization supporting internationalized text | Unicode (any characters) | `[https://example.org/pojem/dvořák](https://example.org/pojem/dvořák)`, `urn:uuid:...` |
| **URL** | Subset of URI/IRI that specifies **how to retrieve/locate** it | ASCII (or IRI-encoded) | `[https://mindforger.com/docs/intro.md](https://mindforger.com/docs/intro.md)` |
| **URN** | Subset of URI/IRI that names a resource **without implying retrieval** | ASCII (or IRI-encoded) | `urn:isbn:...`, `urn:lex:...`, `urn:uuid:...` |

    ### Why URN Feels Awkward in Practice

* **Name vs. locator is a usage distinction, not a hard technical wall.** People routinely use `https://` IRIs as persistent names in RDF/SKOS even if nothing is served at that address, and many `urn:` schemes (like `urn:doi:` or `urn:isbn:`) still rely on resolver services in practice.
* **For PyMindForger:** Opaque IDs or stable `urn:uuid:` / project-scoped IRIs (e.g., `urn:pymf:ku:7e41b902` or `[https://id.mindforger.org/ku/7e41b902](https://id.mindforger.org/ku/7e41b902)`) work fine as identity keys; keep filesystem paths (`doc_path`) and URLs in **provenance/locator fields**, not as the primary identifier.

## SKOS: Simple Knowledge Organization System <!-- Metadata: type: Note; tags: vocabulary; created: 2026-12-20 07:55:46; reads: 12; read: 2026-12-21 00:15:42; revision: 4; modified: 2026-12-20 07:56:44; -->
**SKOS** is a W3C RDF vocabulary designed for **thesauri, taxonomies, classification schemes, and controlled vocabularies**—specifically when you want to organize *concepts and terms* rather than write heavy OWL logic axioms.

* **Core primitive (`skos:Concept`):** Represents an idea/topic with human-facing labels instead of forcing everything into strict object-oriented classes.
* **Lexical labels (gold for your alias/abbreviation problem):**
* `skos:prefLabel` — preferred canonical label (ideally one per language/scope)
* `skos:altLabel` — synonyms, abbreviations, acronyms, legacy names (great for search/NER expansion)
* `skos:hiddenLabel` — typos or suppressed terms useful for indexing without showing them in UI


* **Hierarchical & associative links:**
* `skos:broader` / `skos:narrower` — non-strict hierarchy (unlike `rdfs:subClassOf`, it does **not** enforce formal class-set subsumption or transitivity by default)
* `skos:related` — symmetric non-hierarchical association


* **Mapping across schemes:** `skos:exactMatch`, `skos:closeMatch`, `skos:broadMatch` for aligning your vocabulary with external ones.

---

    ### How They Fit PyMindForger

Use **IRIs** as your canonical IDs (or map your internal IDs like `cmp_regression_eval` 1:1 to IRIs when exporting), and use **SKOS-style concepts + labels** for your **taxonomy/alias/navigation layer**—while keeping your **typed `KnowledgeUnit` schemas and `IS-A` / `REQUIRES` / `CONTRADICTS` contracts** in deterministic pro-code (Pydantic/SQLite) so executing agents get strict validation rather than open-world guesswork.
## Vocabulary <!-- Metadata: type: Note; created: 2026-12-20 07:55:30; reads: 7; read: 2026-12-21 00:15:42; revision: 4; modified: 2026-12-20 07:55:33; -->
In the context of ontologies and Semantic Web engineering, a **vocabulary** is the **declared set of terms (names/identifiers and their human- or machine-readable definitions) used to describe a domain**—typically classes, properties (predicates), and sometimes controlled labels or individuals—**without necessarily committing to heavy logical axioms or formal reasoning rules**.

In practice, people use the word in three slightly overlapping ways, so it helps to separate them:

    ### 1. The Technical / W3C Meaning (Lightweight Ontology)

In Semantic Web standards (RDFS, SKOS, Schema.org), "vocabulary" and "ontology" sit on a spectrum of formality rather than being opposites:

* **Vocabulary:** Focuses on *naming and basic structure*—IRIs for classes and properties, human labels (`rdfs:label`, `skos:prefLabel`), definitions/comments, synonyms (`skos:altLabel`), and simple hierarchies (`rdfs:subClassOf`, `skos:broader`).
* **Ontology:** Adds *stronger semantic commitments*—domain/range constraints, disjointness, cardinality, equivalence, property chains, or logical axioms intended to support inference or consistency checking.

Think of **vocabulary** as the **lexicon + schema catalog** of your graph, and **ontology** as that catalog *plus* the rules governing how those terms behave together.

    ### 2. What a Vocabulary Actually Contains in Code/Data

If you write one down for PyMindForger, it is usually a versioned, closed (or semi-closed) registry of:

* **Allowed classes / unit kinds** (e.g., `Concept`, `Methodology`, `Constraint`, `MetricSpec`)
* **Allowed predicates / relation types** (e.g., `is_a`, `has_part`, `requires`, `supersedes`, `contradicts`)
* **Allowed statuses / facets** (e.g., `provisional`, `verified`, `deprecated`)
* **Canonical labels, aliases, and abbreviations** (mapping surface strings to stable IDs)
* **Optional metadata contracts** (which fields a given class *should* carry, and light domain/range expectations)

    ### 3. Controlled Vocabulary vs. Free Folksonomy

* **Folksonomy / free tagging:** Anyone (or any LLM) invents `ml-eval`, `model_evaluation`, `eval-regression`, `reg_metrics` on the fly.
* **Controlled vocabulary:** Every tag, class, or predicate must resolve to an approved entry (or explicitly enter a `candidate/pending` queue for human approval).

    ### Why This Distinction Matters for PyMindForger

You can **version and freeze a vocabulary** much earlier than you freeze a full ontology. For an "oracle" serving executing agents, the vocabulary is your **API contract** (what enums, predicates, and entity kinds exist), while the ontology layer is where you decide which structural/relational invariants are enforced or audited.
# Axioms <!-- Metadata: type: Note; created: 2026-12-18 18:12:39; reads: 10; read: 2026-12-21 00:15:42; revision: 2; modified: 2026-12-18 18:12:39; -->

## MF semantic memory @ 1 file (non-distributed) <!-- Metadata: type: Note; created: 2026-12-18 18:12:56; reads: 14; read: 2026-12-21 00:15:44; revision: 5; modified: 2026-12-18 18:13:00; -->

## Append 2 file, compact after 100 writes, do not rewrite each time <!-- Metadata: type: Note; created: 2026-12-18 18:13:19; reads: 12; read: 2026-12-21 00:15:45; revision: 2; modified: 2026-12-18 18:13:20; -->

