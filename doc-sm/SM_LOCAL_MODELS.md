# MindForger: Local Models (CPU-only and GPU)

Which local models make MindForger work nicely - Wingman, semantic memory suggestions, embeddings - on a **CPU-only**
laptop and on a **GPU** desktop. Everything runs in [Ollama](https://ollama.com); nothing leaves the machine
(MindForger is privacy first, cloud providers are optional and confirmed before Note text is sent).

* **Standard hardware: NVIDIA RTX 4070 12 GB** (decision D27). A CPU-only laptop is the weakest case - MindForger
  runs there, slower; features are designed for the GPU, not cut down for small CPU models.
* **Measured**: CPU-only, Intel i7-8550U (4 cores / 8 threads, 2018 laptop CPU), 31 GB RAM, Ollama 0.40.25,
  December 2026. Details of the benchmarks: [SM_ONTO_MODELING.md](SM_ONTO_MODELING.md) §5.3.
* **Not measured**: GPU. The RTX 4070 (12 GB) section is an **estimate** from model sizes - verify it with the
  [10-minute recipe](#verify-on-your-machine-10-minutes) and replace the estimates with your numbers.

## TL;DR

| Machine | Chat model (Wingman, suggestions) | Embeddings | Experience |
| --- | --- | --- | --- |
| **No model** | - | - | the semantic memory works fully: rules, anchors, queries, templates (suggestions are the only optional part) |
| **CPU only, 16+ GB RAM** (measured) | **`qwen3.5:2b`** (2.7 GB) - default; `qwen3.5:4b` (3.3 GB) when quality beats speed | `embeddinggemma` (0.6 GB) | usable, not interactive: ~15 s per Note suggestion, ~8 tokens/s of text |
| **GPU 12 GB, e.g. RTX 4070** (estimate) | `qwen3.5:4b` for everything interactive; the largest `qwen3.5` whose file is **≤ ~8 GB** for chat and rewriting | `qwen3-embedding:0.6b` or `embeddinggemma` | interactive: ~1-2 s per Note suggestion (estimate) |
| **Cloud** (optional) | any OpenAI / OpenRouter model | - | best quality for terse list items; Note text leaves the machine |

**Do not use** for MindForger today: decision models (`tev1`, `tev1:0.8b`) - their endpoint fails (below); thinking
modes - MindForger turns thinking off for structured requests, it only costs time.

## What MindForger asks a local model to do

| Feature | Where | What the model must do | Needs |
| --- | --- | --- | --- |
| Wingman chat, rewrite, summarize, ... | *Mind > Wingman LLM* (`Ctrl+/`), Note/Edit > Wingman LLM | write text | fluent text: bigger is better |
| **Suggest Missing Values** | Note / Notebook > Wingman LLM | pick one allowed value per attribute (JSON schema `enum`) | structured output, a small instruct model is enough |
| **Classify List Items** | Notebook > Wingman LLM | pick a category for 25 terse labels per request | structured output; small models are weak here (≤ 33 %) |
| **Ask** | *Recall by Semantics* > Ask (`Ctrl+Shift+Q`) | write 1-3 queries for a question (JSON schema), MindForger runs them | structured output; on a CPU `qwen3.5:2b` wrote correct queries for 6 of 7 test questions in ~40 s each (it fails on less familiar questions) - on the GPU use a bigger model |
| Recall by Embeddings (planned) | *Recall* (`MF_WIP` builds only, disabled) | embeddings of Notes for similarity | not implemented; Wingman's `embeddings()` uses the **chat model** (Ollama `/api/embeddings`) - a separate embedding model setting is in the backlog (P-15) |

Structured output = Ollama `format` with a JSON schema (`/api/chat`, `/api/generate`). It worked on Ollama 0.40.25;
the Ollama 0.24 of this machine's distribution was too old for these tests.

## CPU only (measured)

| Model | Size | Prompt | Output | *Suggest Missing Values* (1 Note) | Correct (30 ML Notes) | Classify 25 list items |
| --- | --- | --- | --- | --- | --- | --- |
| **`qwen3.5:2b`** (Q8_0) | 2.7 GB | 23-87 tok/s | 7.7-8 tok/s | **12-15 s** | **80 %** w/ described values, 40 % w/o | ~40 s (1.6 s/item), 10-17 % answered |
| `qwen3.5:4b` (Q4_K_M) | 3.3 GB | 14-32 tok/s | 3.8-5 tok/s | ~30 s | 87 % (benchmark) | ~70 s (2.8 s/item), 74-81 % answered, ≤ 33 % right |

* **Pick `qwen3.5:2b`** as the default: *Suggest Missing Values* for the 30 incomplete ML Notes takes ~8 minutes and
  is right in 4 of 5 cases - *when the Ontology describes the values* (one sentence doubled the accuracy).
* `qwen3.5:4b` is a little better and half as fast. Use it for an overnight Notebook run or for Wingman text.
* Wingman text on a CPU: a 200-token answer takes ~25 s (2B) or ~40-50 s (4B) after the prompt is read.
* **List items** (terse personal shorthand like "kniha Hobit", "voucher wellness"): no small model is good, the
  language is not the problem. Keywords on classes (`keywords: book, kniha`) categorize 47 % reliably; the model is
  a reviewed hint.
* RAM: the model is loaded once (2.7-3.3 GB) and stays loaded while used; 8 GB RAM works, 16 GB is comfortable.

## GPU 12 GB, e.g. RTX 4070 (estimate - not measured)

Budget the VRAM as **model file + ~1.5-3 GB** (context cache for 8k tokens, CUDA overhead) and keep ~1 GB for the
desktop. A Q4_K_M file needs ~0.6 GB per billion parameters.

| Use | Pick | Why |
| --- | --- | --- |
| *Suggest Missing Values*, *Classify List Items* | `qwen3.5:4b` (3.3 GB) | measured quality on the CPU; on a GPU it should answer in ~1-2 s per Note (10-30x the CPU) - a Notebook run in well under a minute |
| Wingman chat, rewrite, summarize | the largest `qwen3.5` size whose Q4 file is **≤ ~8 GB** (check `ollama show <model>` or the Ollama library) | fits the 12 GB w/ room for the context; text quality grows w/ size |
| Embeddings (when MindForger gets an embedding model setting) | `qwen3-embedding:0.6b` (better zero-shot on the CPU test) or `embeddinggemma` (faster) | both are < 1 GB and can stay loaded next to the chat model |
| Classify List Items, better quality | a larger instruct model (8-14B, Q4) - to be measured | the CPU test only showed small models fail; whether 8-14B fix terse labels is open |

Two models loaded at once (chat + embeddings, or 4B + a big one) need `OLLAMA_MAX_LOADED_MODELS=2` and their sizes
must fit together; otherwise Ollama swaps them (a few seconds per swap).

## Embeddings (measured on the CPU)

| Model | Size | Speed (batch of 32) | Classify list items by nearest neighbours | Zero-shot vs. class descriptions |
| --- | --- | --- | --- | --- |
| `embeddinggemma` | 0.6 GB | **54 ms / label** | 17 % leaf, 22 % top-level | 16 % |
| `qwen3-embedding:0.6b` | 0.6 GB | 157 ms / label | 17 % / 20 % | **28 %** (w/ an instruction prefix) |

Embeddings **do not classify** personal shorthand - the semantic memory does not use them (D20). They remain the
right tool for *similarity* (duplicates, related Notes, the research's proximity graph), which is not measured yet.

## Decision models (`tev1`)

`tev1` (4.3B, 4.6 GB) and `tev1:0.8b` (0.8 GB) answer "pick one of N options" through Ollama's `/v1/systemone`
endpoint. On Ollama 0.40.25 every request - including the documented example - failed in < 1 ms with HTTP 400
(`Value looks like object, but can't find closing '}' symbol`). MindForger asks ordinary instruct models with a JSON
schema `enum` instead: the same "pick one" shape, and it works with every provider. Re-test when Ollama changes.

## Setup

1. **Ollama** - the distribution package, or without root rights the release archive unpacked to the home directory
   (what the measurements used):

   ```sh
   OLLAMA_HOST=127.0.0.1:11435 OLLAMA_MODELS=~/.local/share/ollama-models \
   OLLAMA_NUM_PARALLEL=1 OLLAMA_CONTEXT_LENGTH=8192 \
   ~/.local/opt/ollama-<version>/bin/ollama serve
   ```

   `OLLAMA_NUM_PARALLEL=1` keeps a CPU from splitting itself between requests; 8192 tokens of context cover a Note
   description (MindForger sends at most ~1,500 characters of it) plus the instructions.
2. **Models**: `ollama pull qwen3.5:2b` (CPU) or `ollama pull qwen3.5:4b` (GPU); `embeddinggemma` when needed.
3. **MindForger**: *Mind > Adapt > Wingman* - add an `ollama` provider w/ the URL (`http://127.0.0.1:11434` by default,
   `:11435` for the setup above) and the model name.
4. **Ontology**: describe enum attributes and their values in their Ontology Notes - the cheapest quality boost there is.

## Verify on your machine (10 minutes)

1. Speed: `ollama run --verbose qwen3.5:4b "Explain RMSE in two sentences."` - the `eval rate` is the output speed
   (tokens/s), `prompt eval rate` the reading speed. Compare with the CPU table above.
2. Quality, end-to-end: in the ML Notebook run *Notebook > Wingman LLM > Suggest Missing Values*, then count correct
   suggestions in *View > Ontology > Suggestions* (`direction`: errors and losses are lower-is-better, scores higher-is-better).
3. Write the numbers into this document - the GPU section becomes measured.
