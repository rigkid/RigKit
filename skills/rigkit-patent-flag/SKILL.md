---
name: rigkit-patent-flag
description: >-
  Agent judgment call, not a gate: when the code you just designed or wrote is
  a potentially patentable solution (a new method, algorithm, data structure,
  or way of combining techniques with a technical effect), flag it to the user
  so they can research and decide before it goes public. Use after finishing
  novel technical work, before pushing or releasing to a public repo, writing
  public docs, or demoing; and when the user mentions patent, patentable,
  invention, prior art, or novelty. Not for routine use of known libraries.
---

# patent flag

A skill for you, the agent. There is no hook, script, or CI check for this and there must not be one: whether something is a candidate invention is a judgment, not a keyword match. Using libraries and well-known techniques is fine and is not what this is about. This is about **our own solutions** that may be new.

## When to look

After you finish a piece of technical work (or while designing it), ask once: **did we just invent something, or did we assemble known parts the obvious way?**

Flag it when most of these hold:

- It solves a concrete technical problem in a way you cannot name a standard source for (no library does it, no textbook algorithm, no obvious prior project).
- The *way* is distinctive: a new algorithm, data layout, protocol, signal path, scheduling or caching scheme, or an unusual combination of parts that gives a measurable effect (faster, smaller, lower latency, less memory, Pi-cheap, new capability).
- You would describe it with "novel", "clever", "we figured out a way to...", or the user would call it their trick.

Do not flag:

- Calling a library, wiring packs together, UI, CRUD, formats, glue, config, refactors.
- Textbook algorithms and standard patterns (FFT, overlap-save convolution, ECS, SUDE loop).
- Pure business logic, naming, or look-and-feel (that is design / copyright territory, not this).

When unsure, make the call yourself and say which way you leaned. One short flag is cheap; silence is the failure.

## What to do

1. **Name the candidate** in one to three sentences: the problem, the technical effect, and the step you think is new. Plain words, no legal claims.
2. **Do a quick prior-art pass** if you can (web search, Google Patents, arXiv, GitHub). Report the two or three closest hits with links and how they differ. If you could not search, say so. Never claim "novel" or "patentable"; say "looks new against what I found".
3. **Tell the user in your reply** as a short block titled `Patent flag`: candidate, closest prior art, and the timing note below. Then let them decide. Do not stall the work on it and do not block a commit or push to a private repo.
4. **Hold the disclosure, not the code.** Until the user decides, do not put the inventive detail anywhere public: public repo push, public PR or issue text, release notes, README or docs on a public pack, blog, demo script. Private repos are not public disclosure. Offer to keep the detail out of the public docs and describe the feature by what it does instead of how.
5. **Record the decision** the user gives (file, hold, or publish) in your reply. Do not add markers or files to the repo for it unless they ask.

## Timing note to include

Rules differ by country and change over time. Many jurisdictions (the EU in particular) give essentially no grace period for your own public disclosure, while some (for example the US and Australia) allow a limited window. So the safe habit is: decide before it is public. This is not legal advice; a patent attorney decides novelty and non-obviousness, and a provisional filing is the usual cheap way to hold a date.

## Out of scope

- Third-party patents on libraries, codecs, or formats we use. That is a licensing question; see [rigkit-git-safety](../rigkit-git-safety/SKILL.md) for copyright and licence checks.
- Secrets and PII: also [rigkit-git-safety](../rigkit-git-safety/SKILL.md).
