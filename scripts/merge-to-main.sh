#!/usr/bin/env bash
#
# 把 dev 合并到 main 并推送，但 dev-only 路径不进入 main：
#   - scripts/
#   - .claude/skills/commit-merge/
#
# 前提：先执行 scripts/push.sh，使 dev 与 origin/dev 一致。
#
# 用法：
#   scripts/merge-to-main.sh          # dev -> main
#   scripts/merge-to-main.sh <source> # 指定源分支
#
# 说明：合并通过临时 worktree 完成，不会切走当前分支。
# 如果以后 dev 修改了这些排除路径下的文件，合并时可能出现
# modify/delete 冲突，需要手动处理。
#
set -euo pipefail

cd "$(git rev-parse --show-toplevel)"

SOURCE="${1:-dev}"
TARGET=main
EXCLUDE_PATHS=(
    scripts
    .claude/skills/commit-merge
)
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

is_excluded() {
    local path="$1"
    local ex
    for ex in "${EXCLUDE_PATHS[@]}"; do
        case "$path" in
            "$ex"|"$ex"/*) return 0 ;;
        esac
    done
    return 1
}

# 只有 dev-only 路径的改动时，main 不需要任何合并提交
only_excluded=true
while IFS= read -r path; do
    [ -z "$path" ] && continue
    if ! is_excluded "$path"; then
        only_excluded=false
        break
    fi
done <<< "$changed"

if [ "$only_excluded" = true ]; then
    echo "只有 dev-only 路径的改动，按约定不合并到 $TARGET。"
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
    conflicts=$(git -C "$worktree" diff --name-only --diff-filter=U)
    if [ -z "$conflicts" ]; then
        echo "合并失败，已中止。" >&2
        git -C "$worktree" merge --abort >/dev/null 2>&1 || true
        exit 1
    fi

    all_excluded=true
    while IFS= read -r path; do
        [ -z "$path" ] && continue
        if ! is_excluded "$path"; then
            all_excluded=false
            break
        fi
    done <<< "$conflicts"

    if [ "$all_excluded" != true ]; then
        echo "合并存在 dev-only 路径之外的冲突，已中止：" >&2
        printf '%s\n' "$conflicts" >&2
        git -C "$worktree" merge --abort >/dev/null 2>&1 || true
        exit 1
    fi

    echo "仅 dev-only 路径冲突，按约定从合并结果中剔除。"
fi

# 从合并结果中剔除 dev-only 路径，main 上不保留
for ex in "${EXCLUDE_PATHS[@]}"; do
    if [ -n "$(git -C "$worktree" ls-files -- "$ex")" ]; then
        git -C "$worktree" rm -r -q -f "$ex"
    fi
done

remaining=$(git -C "$worktree" diff --name-only --diff-filter=U)
if [ -n "$remaining" ]; then
    echo "仍有未解决的冲突，已中止：" >&2
    printf '%s\n' "$remaining" >&2
    git -C "$worktree" merge --abort >/dev/null 2>&1 || true
    exit 1
fi

git -C "$worktree" commit -m "合并 $SOURCE 到 $TARGET（排除 ${EXCLUDE_PATHS[*]}）" \
    -m "Co-Authored-By: Claude Code <noreply@anthropic.com>"

git -C "$worktree" push origin "$TARGET"
echo "已将 $SOURCE 合并并推送到 $TARGET（排除 ${EXCLUDE_PATHS[*]}）。"
