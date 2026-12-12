#!/usr/bin/env bash
set -euo pipefail

cd "$(git rev-parse --show-toplevel)"

branch=$(git rev-parse --abbrev-ref HEAD)
if [ "$branch" = "HEAD" ]; then
    echo "当前处于 detached HEAD 状态，无法提交推送。" >&2
    exit 1
fi

expected_branch="${PUSH_BRANCH:-dev}"
if [ "$branch" != "$expected_branch" ]; then
    echo "当前分支是 $branch，不是 $expected_branch，已中止。" >&2
    echo "如确认要在当前分支提交，请执行：PUSH_BRANCH=$branch scripts/push.sh" >&2
    exit 1
fi

git add -A

if git diff --cached --quiet; then
    echo "没有需要提交的改动。"
else
    if [ $# -gt 0 ]; then
        msg="$*"
    else
        msg="更新代码"
    fi

    git commit -m "$msg" -m "Co-Authored-By: Claude Code <noreply@anthropic.com>"
fi

echo "正在推送 $branch 到 origin..."
git push -u origin "$branch"
