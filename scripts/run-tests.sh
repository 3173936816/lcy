#!/usr/bin/env bash
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD_DIR="${BUILD_DIR:-$ROOT/build}"
TEST_DIR="$BUILD_DIR/tests"
TIMEOUT="${TEST_TIMEOUT:-60}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
ROUNDS=1
ROUNDS_SET=0
NO_BUILD=0
VERBOSE=0
LIST_ONLY=0
FILTERS=()

# 非单元测试的演示/常驻程序，默认跳过；显式指定测试名时仍可运行。
SKIP_DEFAULT=(
    http_server_test
    epoll_behavior_test
)

usage()
{
    cat <<'EOF'
用法: scripts/run-tests.sh [选项] [轮数] [测试名...]

反复运行 build/tests 下的测试，用于发现偶发失败。

选项:
  -n, --rounds N     每个测试运行的轮数（默认 1）
      --no-build     不重新构建，直接运行已编译的测试
      --timeout N    单个测试的超时秒数（默认 60，0 表示不限制）
  -v, --verbose      实时输出测试日志（默认仅在失败时输出）
  -l, --list         只列出将运行的测试，不执行
  -h, --help         显示帮助

环境变量:
  BUILD_DIR          构建目录（默认 <repo>/build）
  TEST_TIMEOUT       单个测试超时秒数（默认 60）
  JOBS               构建并发数

示例:
  scripts/run-tests.sh 10               所有测试各跑 10 轮
  scripts/run-tests.sh -n 5 parser      名字包含 parser 的测试各跑 5 轮
  scripts/run-tests.sh --no-build 3 strand_service_test
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        -n|--rounds)
            if [ $# -lt 2 ]; then
                echo "错误: $1 需要一个轮数参数。" >&2
                exit 1
            fi
            ROUNDS="$2"
            ROUNDS_SET=1
            shift 2
            ;;
        --no-build)
            NO_BUILD=1
            shift
            ;;
        --timeout)
            if [ $# -lt 2 ]; then
                echo "错误: --timeout 需要一个秒数参数。" >&2
                exit 1
            fi
            TIMEOUT="$2"
            shift 2
            ;;
        -v|--verbose)
            VERBOSE=1
            shift
            ;;
        -l|--list)
            LIST_ONLY=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        --)
            shift
            while [ $# -gt 0 ]; do
                FILTERS+=("$1")
                shift
            done
            ;;
        -*)
            echo "错误: 未知选项 $1" >&2
            usage >&2
            exit 1
            ;;
        *)
            if [[ "$1" =~ ^[0-9]+$ ]] && [ "$ROUNDS_SET" -eq 0 ] \
                    && [ ${#FILTERS[@]} -eq 0 ]; then
                ROUNDS="$1"
                ROUNDS_SET=1
            else
                FILTERS+=("$1")
            fi
            shift
            ;;
    esac
done

if ! [[ "$ROUNDS" =~ ^[1-9][0-9]*$ ]]; then
    echo "错误: 轮数必须是正整数，当前为: $ROUNDS" >&2
    exit 1
fi
if ! [[ "$TIMEOUT" =~ ^[0-9]+$ ]]; then
    echo "错误: 超时秒数必须是非负整数，当前为: $TIMEOUT" >&2
    exit 1
fi

cd "$ROOT"

if [ "$LIST_ONLY" -eq 0 ] && [ "$NO_BUILD" -eq 0 ]; then
    echo "正在构建测试..."
    cmake -S "$ROOT" -B "$BUILD_DIR" >/dev/null
    cmake --build "$BUILD_DIR" -j"$JOBS" >/dev/null
    echo "构建完成。"
fi

if [ ! -d "$TEST_DIR" ]; then
    echo "错误: 测试目录不存在: $TEST_DIR" >&2
    echo "请先构建，或去掉 --no-build 重新运行。" >&2
    exit 1
fi

TESTS=()
while IFS= read -r name; do
    [ -z "$name" ] && continue
    test_path="$TEST_DIR/$name"

    if [ ${#FILTERS[@]} -eq 0 ]; then
        skip=0
        for s in "${SKIP_DEFAULT[@]}"; do
            if [ "$name" = "$s" ]; then
                skip=1
                break
            fi
        done
        if [ "$skip" -eq 1 ]; then
            continue
        fi
    else
        matched=0
        for f in "${FILTERS[@]}"; do
            if [[ "$name" == *"$f"* ]]; then
                matched=1
                break
            fi
        done
        if [ "$matched" -eq 0 ]; then
            continue
        fi
    fi

    if [ ! -x "$test_path" ]; then
        echo "警告: 测试未构建，已跳过: $name" >&2
        continue
    fi
    TESTS+=("$test_path")
done < <(sed -n 's/^[[:space:]]*add_executable(\([^[:space:]]*\).*/\1/p' \
    "$ROOT/tests/CMakeLists.txt" | sort)

if [ ${#TESTS[@]} -eq 0 ]; then
    echo "没有匹配到任何测试。" >&2
    if [ ${#FILTERS[@]} -gt 0 ]; then
        echo "过滤条件: ${FILTERS[*]}" >&2
    fi
    exit 1
fi

if [ "$LIST_ONLY" -eq 1 ]; then
    echo "将运行 ${#TESTS[@]} 个测试（跳过: ${SKIP_DEFAULT[*]}）:"
    for t in "${TESTS[@]}"; do
        basename "$t"
    done
    exit 0
fi

if [ ${#FILTERS[@]} -eq 0 ]; then
    echo "默认跳过非单元测试: ${SKIP_DEFAULT[*]}"
fi
echo "测试数量: ${#TESTS[@]}，轮数: $ROUNDS，单测超时: ${TIMEOUT}s"

TMP_OUT=$(mktemp)
trap 'rm -f "$TMP_OUT"' EXIT

FAILED=()
TOTAL_RUNS=0
PASSED_RUNS=0

for round in $(seq 1 "$ROUNDS"); do
    echo ""
    echo "===== 第 $round/$ROUNDS 轮 ====="

    for test_path in "${TESTS[@]}"; do
        name=$(basename "$test_path")
        status=0
        TOTAL_RUNS=$((TOTAL_RUNS + 1))

        if [ "$VERBOSE" -eq 1 ]; then
            set +e
            if [ "$TIMEOUT" -gt 0 ]; then
                timeout "${TIMEOUT}s" "$test_path" 2>&1 | tee "$TMP_OUT"
                status=${PIPESTATUS[0]}
            else
                "$test_path" 2>&1 | tee "$TMP_OUT"
                status=${PIPESTATUS[0]}
            fi
            set -e
        else
            if [ "$TIMEOUT" -gt 0 ]; then
                if timeout "${TIMEOUT}s" "$test_path" >"$TMP_OUT" 2>&1; then
                    status=0
                else
                    status=$?
                fi
            else
                if "$test_path" >"$TMP_OUT" 2>&1; then
                    status=0
                else
                    status=$?
                fi
            fi
        fi

        if [ "$status" -eq 0 ]; then
            PASSED_RUNS=$((PASSED_RUNS + 1))
            echo "PASS [$round/$ROUNDS] $name"
        else
            if [ "$status" -eq 124 ]; then
                echo "FAIL [$round/$ROUNDS] $name (超时 ${TIMEOUT}s)"
            else
                echo "FAIL [$round/$ROUNDS] $name (exit $status)"
            fi
            if [ "$VERBOSE" -eq 0 ]; then
                tail -n 30 "$TMP_OUT" | sed 's/^/    /'
            fi
            FAILED+=("round=$round test=$name status=$status")
        fi
    done
done

echo ""
echo "===== 测试汇总 ====="
echo "总运行: $TOTAL_RUNS，通过: $PASSED_RUNS，失败: ${#FAILED[@]}"

if [ ${#FAILED[@]} -gt 0 ]; then
    echo "失败列表:"
    for item in "${FAILED[@]}"; do
        echo "  $item"
    done
    exit 1
fi

echo "全部通过。"
