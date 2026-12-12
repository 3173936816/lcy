---
name: commit-merge
description: 提交并推送 dev 的全部改动，然后合并到 main（排除 scripts/ 和 dev-only skill）。
argument-hint: "[commit message]"
disable-model-invocation: true
---

# Commit and Merge

Run this repo's commit-and-merge workflow using the scripts in `scripts/`.

## Steps

1. Confirm the current branch is `dev`:

   ```bash
   git branch --show-current
   ```

   If it is not `dev`, stop and tell the user to switch to `dev` first. Never merge from another branch.

2. Check for pending work:

   ```bash
   git status --short
   git rev-list --count origin/dev..dev
   ```

   If the working tree is clean and `dev` has no commits ahead of `origin/dev`, say there is nothing to commit or push and stop.

3. Commit and push to dev:

   ```bash
   scripts/push.sh
   ```

   If the invocation includes a commit message, pass it as the first argument:

   ```bash
   scripts/push.sh "<message>"
   ```

   If `scripts/push.sh` is missing, stop and report that this workflow requires the `dev` branch's scripts. If the script fails, stop and report the error.

4. Merge dev into main:

   ```bash
   scripts/merge-to-main.sh
   ```

   The script merges through a temporary worktree and excludes `scripts/` and `.claude/skills/commit-merge/` from main. If it fails, stop and report the error. Do not force-push, rebase, or resolve conflicts automatically.

5. Verify and report:

   ```bash
   git log --oneline -1 dev
   git log --oneline -1 origin/dev
   git log --oneline -1 main
   git log --oneline -1 origin/main
   git ls-tree --name-only main | grep -x scripts || true
   git ls-tree -r --name-only main | grep -x '.claude/skills/commit-merge/SKILL.md' || true
   git diff --name-status main dev
   git status --short
   ```

   Report the dev commit, the main merge commit, whether both branches were pushed, and confirm that `scripts/` and `.claude/skills/commit-merge/` are absent from main and that `main`/`dev` differ only by those dev-only paths.

## Rules

- Never run `git push --force`.
- Never commit or merge on a branch other than `dev`.
- Do not reimplement the merge with a plain `git checkout main && git merge`; use `scripts/merge-to-main.sh`.
