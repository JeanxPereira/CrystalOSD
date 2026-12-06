---
name: commit
description: Use when committing in CrystalOSD — explicit paths, the message form, what never goes in.
---
# commit

- **Commit only when Jean asked.** Never push without his word.
- Stage explicit paths, one by one (`git add -A`, `.`, a directory are refused by the hook). Check `git status --short` before and after.
- Message: `Type(Scope): Short imperative description`, at most 72 characters; Types `Fix Feat Refactor Perf Build Docs GS`; Scopes `Core Renderer Scene App Assets Audio Shaders CI Project`. Body optional, explains why.
- Never any attribution to Claude or AI: no `Co-Authored-By`, no "Generated with" (the hook refuses it).
- Never `--amend`, `rebase`, `reset --hard`, force push, `git clean` (refused unless `CLOCK_ALLOW=1`, which only Jean sets).
- Before committing an app change: every `--golden check` passes on Debug and Release.
- Never commit dumps, BIOS images, memory cards, captures or golden baselines; the only Sony data in git is `Resources/`.
