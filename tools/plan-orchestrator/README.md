# Plan 오케스트레이터

`Plan.md`가 **자율 에이전트의 단 한 번 실행(1-shot)으로 Phase A 방법 2와
Phase B 방법 1을 모두 완성할 수 있는 구조인지**를 검증하고, 결함을 자동으로
패치해 그 구조로 수렴시키는 도구다. 정적 비평 루프 방식이며, 실제 빌드/QEMU
실행은 하지 않는다.

## 동작 방식

```
라운드 반복:
  1) 비평 에이전트 N개를 서로 다른 렌즈로 병렬 fan-out
     (부트로더 / 커널·인터럽트 / 빌드·툴체인 / UEFI / Swift GUI /
      검증 자동화 / 에이전트 실행가능성)
  2) 각 에이전트가 "여기서 멈춘다"는 지점을 JSON 결함으로 보고
  3) blocking 결함이 0 이면 무결점 라운드 +1
       -> CLEAN_STREAK 라운드 연속 무결점이면 "1-shot 가능"으로 수렴, 종료
  4) 결함이 있으면 편집 에이전트가 Plan.md 를 직접 패치하고 다음 라운드
```

수렴할 때까지(또는 MAX_ROUNDS까지) 반복하므로, 의도적으로 토큰을 태워
"확실히 되는 계획 구조"를 찾아내는 데 목적이 있다.

## 사전 조건

- `jq`
- `claude` CLI (로그인/구성 완료)

## 실행

```sh
tools/plan-orchestrator/orchestrate.sh
# 또는
make plan-verify
```

옵션은 환경 변수로 준다.

```sh
CRITICS=7 MAX_ROUNDS=10 CLEAN_STREAK=3 FAIL_ON=blocking+major \
  tools/plan-orchestrator/orchestrate.sh
```

| 변수 | 기본값 | 의미 |
|---|---|---|
| `PLAN` | `Plan.md` | 검증/수정 대상 |
| `CRITICS` | `5` | 라운드당 병렬 비평 에이전트 수 |
| `MAX_ROUNDS` | `8` | 최대 라운드 |
| `CLEAN_STREAK` | `2` | 수렴에 필요한 연속 무결점 라운드 수 |
| `FAIL_ON` | `blocking` | `blocking` 또는 `blocking+major` |
| `CRITIC_MODEL` | `sonnet` | 비평 모델 |
| `EDITOR_MODEL` | `opus` | 편집 모델 |

## 산출물

`tools/plan-orchestrator/runs/<타임스탬프>/` (git 미추적):

- `round_NN/critic_*.json` — 각 비평 에이전트의 결함
- `round_NN/findings.json` / `findings.md` — 라운드 결함 집계
- `round_NN/Plan.before.md`, `Plan.after.md`, `Plan.diff` — 패치 추적
- `round_NN/editor.summary.txt` — 편집 요약
- `REPORT.md` — 최종 판정 + 라운드별 결함 추이 + 누적 비용

## 주의

- 이 도구는 `Plan.md`를 **직접 수정**한다. 실행 전 git 커밋/스태시를 권장한다.
  각 라운드의 before/after/diff 가 runs/ 에 보존된다.
- 정적 비평이므로 "에이전트가 멈출 구조적 결함"을 잡는 데 강하고, 실제
  컴파일/부팅 오류는 잡지 못한다. 그 단계가 필요하면 빌드+QEMU 실행 루프를
  후속으로 붙인다.
