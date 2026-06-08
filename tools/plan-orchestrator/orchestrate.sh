#!/usr/bin/env bash
#
# CSMOS Plan 오케스트레이터 (정적 비평 루프, Bash + claude CLI 헤드리스)
#
# Plan.md 를 "자율 에이전트가 1-shot 으로 실행 가능한가" 관점에서
# 여러 독립 비평 에이전트로 fan-out 검증하고, 결함을 모아 편집 에이전트가
# Plan.md 를 패치한다. K 라운드 연속 무결점(blocking 0)이 될 때까지 반복한다.
#
# 사용법:
#   tools/plan-orchestrator/orchestrate.sh
#   CRITICS=7 MAX_ROUNDS=10 CLEAN_STREAK=2 tools/plan-orchestrator/orchestrate.sh
#
# 환경 변수(기본값):
#   PLAN=Plan.md           검증/수정 대상 계획 파일 (저장소 루트 기준 상대경로)
#   CRITICS=5              라운드당 병렬 비평 에이전트 수
#   MAX_ROUNDS=8           최대 라운드 수
#   CLEAN_STREAK=2         "1-shot 가능" 판정에 필요한 연속 무결점 라운드 수
#   FAIL_ON=blocking       fail 판정 기준: blocking | blocking+major
#   CRITIC_MODEL=sonnet    비평 에이전트 모델
#   EDITOR_MODEL=opus      편집 에이전트 모델
#   CLAUDE_BIN=claude      claude CLI 경로
#
set -uo pipefail

# ── 위치 파악 ────────────────────────────────────────────────────────────
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
cd "$REPO_ROOT"

PLAN="${PLAN:-Plan.md}"
CRITICS="${CRITICS:-5}"
MAX_ROUNDS="${MAX_ROUNDS:-8}"
CLEAN_STREAK="${CLEAN_STREAK:-2}"
FAIL_ON="${FAIL_ON:-blocking}"
CRITIC_MODEL="${CRITIC_MODEL:-sonnet}"
EDITOR_MODEL="${EDITOR_MODEL:-opus}"
CLAUDE_BIN="${CLAUDE_BIN:-claude}"

CRITIC_TMPL="$SCRIPT_DIR/prompts/critic.txt"
EDITOR_TMPL="$SCRIPT_DIR/prompts/editor.txt"

STAMP="$(date +%Y%m%d-%H%M%S)"
RUN_DIR="$SCRIPT_DIR/runs/$STAMP"
mkdir -p "$RUN_DIR"

# 비평 렌즈: 라운드 안에서 에이전트마다 다른 관점을 강제해 커버리지를 넓힌다.
LENSES=(
  "부트로더 (BIOS stage1/stage2, payload header, UEFI BOOTX64.EFI)"
  "커널/인터럽트 (PIC/IOAPIC, IRQ1, LAPIC EOI, 콘솔/입력 초기화 순서)"
  "빌드/툴체인 (Makefile 타깃, x86_64-elf-gcc, lld PE32+, 의존성 설치)"
  "UEFI/펌웨어 (GOP framebuffer handoff, GPT+FAT32 ESP, OVMF, VGA 부재)"
  "macOS Swift USB GUI (diskutil 파싱, 권한 상승, 이동식 디스크 차단)"
  "검증 자동화 (QEMU 성공 기준의 자동 판정 가능성, 로그 마커)"
  "에이전트 실행가능성 (미확정 결정, 모호성, 단계 간 선결조건 누락)"
)

# ── 사전 점검 ────────────────────────────────────────────────────────────
need() { command -v "$1" >/dev/null 2>&1 || { echo "[오류] '$1' 가 필요합니다."; exit 1; }; }
need jq
need "$CLAUDE_BIN"
[ -f "$PLAN" ] || { echo "[오류] 계획 파일이 없습니다: $PLAN"; exit 1; }
[ -f "$CRITIC_TMPL" ] || { echo "[오류] 비평 템플릿이 없습니다: $CRITIC_TMPL"; exit 1; }
[ -f "$EDITOR_TMPL" ] || { echo "[오류] 편집 템플릿이 없습니다: $EDITOR_TMPL"; exit 1; }

echo "════════════════════════════════════════════════════════════════"
echo " CSMOS Plan 오케스트레이터"
echo "  계획파일   : $PLAN"
echo "  비평 에이전트: $CRITICS / 라운드   최대 라운드: $MAX_ROUNDS"
echo "  수렴 기준  : blocking 0 이 $CLEAN_STREAK 라운드 연속"
echo "  fail 기준  : $FAIL_ON"
echo "  모델       : 비평=$CRITIC_MODEL  편집=$EDITOR_MODEL"
echo "  실행 로그  : $RUN_DIR"
echo "════════════════════════════════════════════════════════════════"

TOTAL_COST=0
add_cost() { # $1 = claude json 파일
  local c
  c="$(jq -r '.total_cost_usd // 0' "$1" 2>/dev/null || echo 0)"
  TOTAL_COST="$(awk -v a="$TOTAL_COST" -v b="$c" 'BEGIN{printf "%.4f", a+b}')"
}

# claude 출력(.result)에서 모델이 낸 자유 텍스트를 그대로 꺼낸다(편집 요약용).
result_text() { # $1 = raw json 파일  -> stdout
  jq -r '.result // ""' "$1" 2>/dev/null
}

# .result 에서 JSON 객체만 견고하게 추출한다(비평 결과용).
# 모델이 JSON 앞뒤로 산문이나 코드펜스를 붙여도 첫 '{' ~ 마지막 '}' 만 취한다.
extract_json() { # $1 = raw json 파일  -> stdout (JSON 후보)
  result_text "$1" \
    | sed '/^[[:space:]]*```/d' \
    | perl -0777 -ne 'if (/(\{.*\})/s) { print $1 }'
}

# ── 비평 1회 호출(백그라운드에서 호출됨) ────────────────────────────────
run_critic() { # $1 = 인덱스  $2 = 라운드 디렉터리
  local idx="$1" rdir="$2"
  local lens="${LENSES[$(( (idx-1) % ${#LENSES[@]} ))]}"
  local prompt
  prompt="$(sed -e "s|{{PLAN}}|$PLAN|g" -e "s|{{LENS}}|$lens|g" "$CRITIC_TMPL")"

  local raw="$rdir/critic_${idx}.raw.json"
  local out="$rdir/critic_${idx}.json"
  local cand="$rdir/critic_${idx}.txt"
  local attempt iserr

  # 스로틀/일시적 오류에 대비해 최대 3회 재시도(지수 백오프)
  for attempt in 1 2 3; do
    "$CLAUDE_BIN" -p "$prompt" \
      --output-format json \
      --model "$CRITIC_MODEL" \
      --allowedTools Read,Grep,Glob \
      --add-dir "$REPO_ROOT" \
      >"$raw" 2>"$rdir/critic_${idx}.err" || true

    iserr="$(jq -r '.is_error // false' "$raw" 2>/dev/null)"
    extract_json "$raw" >"$cand"
    if [ "$iserr" != "true" ] && jq -e . "$cand" >/dev/null 2>&1; then
      cp "$cand" "$out"
      return 0
    fi
    sleep $(( attempt * 4 ))
  done

  # 끝까지 실패 → blocking 으로 기록한다. (실패가 '무결점 라운드'로
  # 오판되어 거짓 수렴하는 것을 막기 위해 severity 는 반드시 blocking.)
  cat >"$out" <<EOF
{"verdict":"fail","findings":[{"severity":"blocking","category":"실행오류","location":"critic_${idx}","problem":"비평 에이전트가 3회 시도에도 유효한 결과를 반환하지 못함(스로틀/파싱 실패). 이 라운드는 신뢰할 수 없음","fix":"CRITICS 를 줄이거나 재실행. 거짓 수렴 방지를 위해 blocking 으로 집계함"}]}
EOF
}

# ── 메인 루프 ────────────────────────────────────────────────────────────
streak=0
verdict="미수렴"
for (( round=1; round<=MAX_ROUNDS; round++ )); do
  rdir="$RUN_DIR/round_$(printf '%02d' "$round")"
  mkdir -p "$rdir"
  cp "$PLAN" "$rdir/Plan.before.md"

  echo ""
  echo "─── 라운드 $round / $MAX_ROUNDS ── 비평 $CRITICS 개 fan-out ───"

  pids=()
  for (( i=1; i<=CRITICS; i++ )); do
    run_critic "$i" "$rdir" &
    pids+=("$!")
    sleep "${STAGGER:-2}"   # 동시 다발 호출 스로틀 완화
  done
  for pid in "${pids[@]}"; do wait "$pid"; done

  # 비용 집계
  for (( i=1; i<=CRITICS; i++ )); do add_cost "$rdir/critic_${i}.raw.json"; done

  # findings 집계
  jq -s 'map(.findings // []) | add // []' "$rdir"/critic_*.json >"$rdir/findings.json"

  blocking=$(jq '[.[]|select(.severity=="blocking")]|length' "$rdir/findings.json")
  major=$(jq    '[.[]|select(.severity=="major")]|length'    "$rdir/findings.json")
  minor=$(jq    '[.[]|select(.severity=="minor")]|length'    "$rdir/findings.json")

  echo "  결함: blocking=$blocking  major=$major  minor=$minor  (누적 비용 \$$TOTAL_COST)"

  # fail 판정
  bad="$blocking"
  if [ "$FAIL_ON" = "blocking+major" ]; then
    bad=$(( blocking + major ))
  fi

  if [ "$bad" -eq 0 ]; then
    streak=$(( streak + 1 ))
    echo "  ✓ 무결점 라운드 ($streak/$CLEAN_STREAK)"
    if [ "$streak" -ge "$CLEAN_STREAK" ]; then
      verdict="수렴: 1-shot 실행 가능 구조 도달"
      echo "  ★ $verdict"
      break
    fi
    continue
  fi

  streak=0

  # 사람이 읽을 결함 요약
  jq -r 'sort_by(.severity)|.[]|"- [\(.severity)] (\(.category)) \(.location): \(.problem)\n    → \(.fix)"' \
    "$rdir/findings.json" >"$rdir/findings.md"

  echo "  → 편집 에이전트가 $PLAN 패치 중..."
  # 편집 프롬프트 생성: {{PLAN}} 치환 후, {{FINDINGS}} 줄을 findings.json
  # 파일 내용으로 스트리밍 치환한다(여러 줄 JSON 을 awk -v 로 넘기면 깨지므로
  # getline 으로 파일에서 읽어 넣는다).
  eprompt_file="$rdir/editor.prompt.txt"
  sed "s|{{PLAN}}|$PLAN|g" "$EDITOR_TMPL" \
    | awk -v ff="$rdir/findings.json" '
        /\{\{FINDINGS\}\}/ { while ((getline line < ff) > 0) print line; close(ff); next }
        { print }
      ' >"$eprompt_file"

  eraw="$rdir/editor.raw.json"
  "$CLAUDE_BIN" -p "$(cat "$eprompt_file")" \
    --output-format json \
    --model "$EDITOR_MODEL" \
    --allowedTools Read,Edit,Write,Grep,Glob \
    --permission-mode acceptEdits \
    --add-dir "$REPO_ROOT" \
    >"$eraw" 2>"$rdir/editor.err" || true
  add_cost "$eraw"
  result_text "$eraw" >"$rdir/editor.summary.txt" || true

  cp "$PLAN" "$rdir/Plan.after.md"
  diff -u "$rdir/Plan.before.md" "$rdir/Plan.after.md" >"$rdir/Plan.diff" 2>/dev/null || true
  echo "  편집 요약: $(head -n 3 "$rdir/editor.summary.txt" 2>/dev/null | tr '\n' ' ')"
done

# ── 최종 리포트 ──────────────────────────────────────────────────────────
REPORT="$RUN_DIR/REPORT.md"
{
  echo "# CSMOS Plan 오케스트레이터 리포트"
  echo ""
  echo "- 일시: $STAMP"
  echo "- 계획파일: $PLAN"
  echo "- 결과: **$verdict**"
  echo "- 실행 라운드: $round"
  echo "- 누적 비용(USD): \$$TOTAL_COST"
  echo "- 설정: CRITICS=$CRITICS MAX_ROUNDS=$MAX_ROUNDS CLEAN_STREAK=$CLEAN_STREAK FAIL_ON=$FAIL_ON"
  echo ""
  echo "## 라운드별 결함 추이"
  echo ""
  echo "| 라운드 | blocking | major | minor |"
  echo "|---|---|---|---|"
  for d in "$RUN_DIR"/round_*; do
    [ -f "$d/findings.json" ] || continue
    b=$(jq '[.[]|select(.severity=="blocking")]|length' "$d/findings.json")
    m=$(jq '[.[]|select(.severity=="major")]|length'    "$d/findings.json")
    n=$(jq '[.[]|select(.severity=="minor")]|length'    "$d/findings.json")
    echo "| $(basename "$d") | $b | $m | $n |"
  done
} >"$REPORT"

echo ""
echo "════════════════════════════════════════════════════════════════"
echo " 결과: $verdict"
echo " 누적 비용: \$$TOTAL_COST"
echo " 리포트: $REPORT"
echo " 현재 $PLAN 은 마지막 라운드까지 패치된 상태입니다 (git diff 로 확인)."
echo "════════════════════════════════════════════════════════════════"

# 수렴 실패 시 비정상 종료코드
case "$verdict" in
  수렴*) exit 0 ;;
  *)     exit 2 ;;
esac
