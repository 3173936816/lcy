#!/usr/bin/env bash
#
# 把 dev 合并到 main 并推送，但 scripts/ 只在 dev 保留，不进入 main。
#
# 前提：先执行 scripts/push.sh，使 dev 与 origin/dev 一致。
#
# 用法：
#   scripts/merge-to-main.sh          # dev -> main
#   scripts/merge-to-main.sh <source> # 指定源分支
#
# 说明：合并通过临时 worktree 完成，不会切走当前分支。
# 如果以后 dev 修改了 scripts/ 下的文件，合并时可能出现
# modify/delete 冲突，需要手动处理。
#
set -euo pipefail

cd "$(git rev-parse --show-toplevel)"

SOURCE="${1:-dev}"
TARGET=main
EXCLUDE_DIR=scripts
current=$(git rev-parse --abbrev-ref HEAD)

if [ "$current" = "$TARGET" ]; then
    echo "当前在 $TARGET 分支上，请先切回 $SOURCE 再执行。" >&2
    exit 1
fi

# 已跟踪文件必须干净；未跟踪文件（例如脚本本身）不影响合并
if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
    echo "工作区还有未提交的改动，请先运行 scripts/push.sh。" >&2
    git status --short --untracked-files=no >&2
    exit 1
fi

git fetch origin

# 源分支必须已推送，避免 main 与 origin/dev 不一致
if [ "$(git rev-parse "$SOURCE")" != "$(git rev-parse "origin/$SOURCE")" ]; then
    echo "$SOURCE 与 origin/$SOURCE 不一致，请先运行 scripts/push.sh。" >&2
    exit 1
fi

# 本次合并将带入的文件
changed=$(git diff --name-only "origin/$TARGET...$SOURCE")
if [ -z "$changed" ]; then
    echo "$SOURCE 没有需要合并到 $TARGET 的改动。"
    exit 0
fi

# 只有 scripts/ 的改动时，main 不需要任何合并提交
if ! printf '%s\n' "$changed" | grep -qv "^${EXCLUDE_DIR}/"; then
    echo "只有 ${EXCLUDE_DIR}/ 的改动，按约定不合并到 $TARGET。"
    exit 0
fi

# 在临时 worktree 中完成合并，避免切换当前分支
worktree=$(mktemp -d)
rmdir "$worktree"

cleanup() {
    git worktree remove --force "$worktree" >/dev/null 2>&1 || rm -rf "$worktree"
}
trap cleanup EXIT

git worktree add --quiet "$worktree" "$TARGET"
git -C "$worktree" pull --ff-only origin "$TARGET"

if ! git -C "$worktree" merge --no-ff --no-commit "$SOURCE"; then
    echo "合并存在冲突，已中止。" >&2
    git -C "$worktree" merge --abort >/dev/null 2>&1 || true
    exit 1
fi

# 从合并结果中剔除 scripts/，main 上不保留该目录
if git -C "$worktree" ls-files --error-unmatch "$EXCLUDE_DIR" >/dev/null 2>&1; then
    git -C "$worktree" rm -r -q -f "$EXCLUDE_DIR"
fi

git -C "$worktree" commit -m "合并 $SOURCE 到 $TARGET（排除 $EXCLUDE_DIR/）" \
    -m "Co-Authored-By: Claude Code <noreply@anthropic.com>"

git -C "$worktree" push origin "$TARGET"
echo "已将 $SOURCE 合并并推送到 $TARGET（排除 $EXCLUDE_DIR/）。"
