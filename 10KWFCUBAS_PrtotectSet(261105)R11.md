---
name: 10KWFCUBAS_PrtotectSet(261105)R11
description: 현대자동차 10kWFC 2차년도 22S1P NCM 보조배터리 팩 BMS — 구현 코드(V0.29) 기준 보호 설정·판정 정밀표 (R10 이후 변경 반영)
project: HDFC 10kW FC 2nd / F28069 Pack BMS
revision: R11
date: 2026-11-05
firmware: Product_Type 0 / Product_Version 29 (Ver 0.29) — 소스 HEAD e68cf6b (261105)
sources:
  - SysInclude/parameter.h            (임계·유지시간)
  - SysSoure/DSP28x_Project.c         (Cal80VSysAlarmtCheck / Cal80VSysFaultCheck / Cal80VSysTemperatureHandle)
  - SysSoure/main.c                   (판정 호출, 통신 끊김, BATIC 온도 취득, 셀 온도 복사)
  - SysSoure/BAT_LTC6802.c            (NTC 변환, 다이 온도 읽기)
  - SysSoure/BATAlgorithm.c           (CalP56CurrentLimit)
  - C2806Xinclude/DSP28x_Project.h    (Hyst_On / Hyst_Off)
  - 10KWFCUBAS_PrtotectSet(260909)R10.md
note: R10 과 같이 **실제 구현 코드를 읽어 정리한 문서**다. 설정표(엑셀 R9)와 어긋나는 부분은 9 항에 모았다.
      R10(Ver 0.21) 이후 펌웨어에서 바뀐 보호 동작은 8 항에 모았다.
---

# 보호 설정·판정 정밀표 R11 (261105, Ver 0.29)

## 1. 문서 목적

- R10(260909, Ver 0.21) 이후 펌웨어 V0.22 ~ V0.29 에서 바뀐 보호 동작을 반영해 **현 코드 기준 전체 표**를 다시 만든다.
- 임계값은 R10 과 동일하다. 바뀐 것은 **판정 입력 변수·유지시간·판정 게이트·비활성 항목**이다.
- 설정표(엑셀) 개정과 시험 판정 기준으로 쓴다.

### 1-1. R10 → R11 변경 요약

| 펌웨어 | 항목 | 변경 | 상세 |
|---|---|---|---|
| V0.22 → V0.23 | No.35 ISOSPI_Err | 판정 구현(200회 연속 실패) → **일시 비활성**(항상 0) | 8-3 |
| V0.24 | No.11 · 26 셀 전압편차 | \|I\| ≤ 56 A(1C) 구간에서만 판정 | 8-1 |
| V0.25 | No.11 · 26 셀 전압편차 | 56 A 이하 **2000 ms 유지** 후 판정, 기동 직후 2 s 보류 | 8-1 |
| V0.29 | No.27 · 28 · 29 셀 온도 차단 | 유지시간 0 → **5000 ms** | 8-2 |
| V0.29 (261105, e68cf6b) | No.6 · 7 · 21 · 22 팩 온도 경고·차단 | 판정 입력 셀 22점 평균 → **BATIC(LTC6804 Slave1 다이) 온도** | 8-4 |

---

## 2. 판정 기반

### 2-1. 시간 기준

| 항목 | 값 | 근거 |
|---|---|---|
| 판정 주기 | **1 ms** | `ConfigCpuTimer(&CpuTimer0, 80, 1000)` ([main.c:313](SysSoure/main.c#L313)). V0.28 부터 외부 크리스털 20 MHz 기준 PRD 80000 고정 |
| 카운터 1 tick | 1 ms | 경고·차단 카운터 모두 이 주기로 증가 |
| 판정 호출 | 매 주기 1회 | `INITOK == 1` 일 때만 ([main.c:1166-1177](SysSoure/main.c#L1166-L1177)) |
| 호출 순서 | 경고 → 차단 | `Cal80VSysAlarmtCheck` → `Cal80VSysFaultCheck` |
| 전류한계 갱신 | 100 ms | `CalP56CurrentLimit` 100 ms 슬롯 |
| 셀 온도 Max/Min/편차/평균 산출 | **300 ms** | `Cal80VSysTemperatureHandle` ([main.c:1783](SysSoure/main.c#L1783)) |
| 셀 온도 원시 갱신 | 채널당 약 60 ms, 11채널 1순환 약 0.75 s | 메인 루프 `CellTempssampling > 50` ([main.c:926-948](SysSoure/main.c#L926-L948)) |
| BATIC 다이 온도 갱신 | 약 60 ms, **직전 샘플 사용(1주기 지연)** | 대입이 읽기보다 앞 ([main.c:943-946](SysSoure/main.c#L943-L946)) |

### 2-2. 비교 매크로

[DSP28x_Project.h:85-86](C2806Xinclude/DSP28x_Project.h#L85-L86)

```c
#define Hyst_On(Value, SetValue)   ((Value) >= (SetValue))   // 켜짐 조건 : 이상
#define Hyst_Off(Value, RstValue)  ((Value) <= (RstValue))   // 꺼짐 조건 : 이하
```

- 경고 상한 항목 : 발생 `Hyst_On`, 해제 `Hyst_Off`.
- 경고 하한 항목(저전압·저온·저SOC) : 발생 `Hyst_Off`, 해제 `Hyst_On`. 이름만 반대이고 부등호 방향은 맞다.
- 차단은 매크로 없이 `>=` / `<=` 직접 비교. 방향 동일.

### 2-3. 경고 공통 골격

```c
if(Hyst_On(측정값, 발생임계))                   // ① 발생 조건 (경계값 포함)
{
    if(cnt <  Delay){ ++cnt; }                  // ② Delay 에서 포화
    if(cnt >= Delay){ 경고비트 = 1; }           // ③ 정확히 Delay ms 에 SET
}
else
{
    if(경고비트 == 0){ cnt = 0; }               // ④ 미발생 상태에서만 리셋
    if(Hyst_Off(측정값, 해제임계))              // ⑤ 해제 조건
    {
        cnt = 0;  경고비트 = 0;                 // ⑥ 지연 없이 즉시 해제
    }
}
```

발생임계와 해제임계 사이 구간에서는 직전 상태가 유지된다(히스테리시스).

### 2-4. 차단 공통 골격

```c
if(측정값 >= 차단임계)                          // ① 이상 (하한 항목은 <= 이하)
{
    cnt++;                                      // ② 무조건 선증가
    순시비트 = 1;
    if(cnt > Delay)                             // ③ 초과 비교
    {
        cnt = Delay + 10;                       // ④ 포화
        차단비트 = 1;                           // ⑤ 래치 — 자동 해제 없음
    }
}
else
{
    cnt = 0;                                    // (일부 항목만 순시비트 = 0)
}
```

- 실제 지연 = **Delay + 1 tick**. 「즉시 0」은 **1 ms**, 5000 은 **5001 ms**.
- 차단 복귀는 `Ifcu_BSAReset`(0x450) 또는 전원 재투입.

---

## 3. 경고 15 항목 정밀표 (Ver 0.29)

| No | 항목 | 측정 변수 | 발생 조건 | 해제 조건 | 밴드 | Delay | 0x603 | R10 대비 |
|--:|---|---|---|---|--:|--:|:--:|---|
| 1 | `Bsa_WrnOC` | `Bat80VCurrentAsbF` | **450.0 A 이상** | **405.0 A 이하** | 45.0 A | 100 ms | bit0 | — |
| 2 | `Bsa_WrnSocH` | `Bat80VSOCF` | **95.0 % 이상** | **92.15 % 이하** | 2.85 % | 100 ms | bit1 | — |
| 3 | `Bsa_WrnSocL` | `Bat80VSOCF` | **5.0 % 이하** | **5.25 % 이상** | 0.25 % | 100 ms | bit2 | — |
| 4 | `Bsa_WrnOv` | `Bat80VVoltageF` | **90.86 V 이상** | **88.1342 V 이하** | 2.7258 V | 100 ms | bit3 | — |
| 5 | `Bsa_WrnUv` | `Bat80VVoltageF` | **65.45 V 이하** | **68.7 V 이상** | 3.25 V | 100 ms | bit4 | — |
| 6 | `Bsa_WrnOt` | **`Bat80VBATICTemperatureF`** | **47.0 ℃ 이상** | **44.65 ℃ 이하** | 2.35 ℃ | 100 ms | bit5 | **입력 변경(261105)** |
| 7 | `Bsa_WrnUt` | **`Bat80VBATICTemperatureF`** | **−20.0 ℃ 이하** | **−19.0 ℃ 이상** | 1.0 ℃ | 100 ms | bit6 | **입력 변경(261105)** |
| 8 | `Bsa_WrnUnbalPwr` | `Bat80VUnbalCurrentF` | **0 A 초과** | **0 A 이하** | 없음 | 10 000 ms | bit7 | — |
| 9 | `Bsa_WrnCellOv` | `Bat80VCellMaxVoltageF` | **4.15 V 이상** | **4.12925 V 이하** | 0.02075 V | 100 ms | bit8 | — |
| 10 | `Bsa_WrnCellUv` | `Bat80VCellMinVoltageF` | **3.00 V 이하** | **3.015 V 이상** | 0.015 V | 100 ms | bit9 | — |
| 11 | `Bsa_WrnCellUnbalV` | `Bat80VCellDivVoltageF` | **0.2 V 이상** | **0.0666667 V 이하** | 0.1333 V | 100 ms | bit10 | **게이트 추가(V0.24/25)** |
| 12 | `Bsa_WrnCellOt` | `Bat80VCellMaxTemperatureF` | **55.0 ℃ 이상** | **52.25 ℃ 이하** | 2.75 ℃ | 100 ms | bit11 | — |
| 13 | `Bsa_WrnCellUt` | `Bat80VCellMinTemperatureF` | **−25.0 ℃ 이하** | **−23.5 ℃ 이상** | 1.5 ℃ | 100 ms | bit12 | — |
| 14 | `Bsa_WrnCellUnbalTmp` | `Bat80VCellDivTemperatureF` | **10.0 ℃ 이상** | **5.0 ℃ 이하** | 5.0 ℃ | 100 ms | bit13 | — |
| 15 | `BPA_WrnVcuCan_Err` | `SysCanRxCount` | **10 회 이상** | **10 회 미만** | — | 즉시 | bit14 | — |

- No.11 은 \|I\| ≤ 56 A 가 2000 ms 유지된 상태에서만 판정한다(8-1). 보류 중에는 직전 비트 유지.
- No.15 는 100 ms 슬롯 카운트라 10 회 = 1 초 미수신. 수신 재개 시 즉시 해제 ([main.c:1403-1414](SysSoure/main.c#L1403-L1414)). V0.16 부터 경고 전용(차단 경로 없음).
- 코드 위치 : [DSP28x_Project.c:477](SysSoure/DSP28x_Project.c#L477) `Cal80VSysAlarmtCheck`. 팩 온도 [592](SysSoure/DSP28x_Project.c#L592)·[617](SysSoure/DSP28x_Project.c#L617), 셀 온도 [741](SysSoure/DSP28x_Project.c#L741)·[762](SysSoure/DSP28x_Project.c#L762)·[783](SysSoure/DSP28x_Project.c#L783).

---

## 4. 차단 21 항목 정밀표 (Ver 0.29)

| No | 항목 | 측정 변수 | 조건 | 설정 Delay | **실제 지연** | 0x603 | 상태 / R10 대비 |
|--:|---|---|---|--:|--:|:--:|---|
| 16 | `Bsa_FltOc` | `Bat80VCurrentAsbF` | **505.0 A 이상** | 0 | 1 ms | bit16 | — |
| 17 | `Bsa_FltctSocH` | `Bat80VSOCF` | **100.0 % 이상** | 0 | 1 ms | bit17 | — |
| 18 | `Bsa_FlttctSocL` | `Bat80VSOCF` | **0.0 % 이하** | 0 | 1 ms | bit18 | — |
| 19 | `Bsa_FltOv` | `Bat80VVoltageF` | **91.3 V 이상** | 0 | 1 ms | bit19 | R9 92.4 미반영(설계 결정) |
| 20 | `Bsa_FltUv` | `Bat80VVoltageF` | **58.3 V 이하** | 0 | 1 ms | bit20 | — |
| 21 | `Bsa_FltOt` | **`Bat80VBATICTemperatureF`** | **52.0 ℃ 이상** | 0 | 1 ms | bit21 | **입력 변경(261105)** |
| 22 | `Bsa_FltUt` | **`Bat80VBATICTemperatureF`** | **−27.0 ℃ 이하** | 0 | 1 ms | bit22 | **입력 변경(261105)** |
| 23 | `Bsa_FltUnbalPwr` | `Bat80VUnbalCurrentF` | (0 A 초과) | 15 000 | — | bit23 | **차단 중**(261220 이후), 비트 강제 0 |
| 24 | `Bsa_FltCellOv` | `Bat80VCellMaxVoltageF` | **4.20 V 이상** | 0 | 1 ms | bit24 | — |
| 25 | `Bsa_FltCellUv` | `Bat80VCellMinVoltageF` | **2.65 V 이하** | 0 | 1 ms | bit25 | — |
| 26 | `Bsa_FltCellUnbalVlt` | `Bat80VCellDivVoltageF` | **0.40 V 이상** | 0 | 1 ms | bit26 | **게이트 추가(V0.24/25)** |
| 27 | `Bsa_FltCellOt` | `Bat80VCellMaxTemperatureF` | **60.0 ℃ 이상** | **5000** | **5001 ms** | bit27 | **0 → 5000(V0.29)** |
| 28 | `Bsa_FltCellUt` | `Bat80VCellMinTemperatureF` | **−30.0 ℃ 이하** | **5000** | **5001 ms** | bit28 | **0 → 5000(V0.29)** |
| 29 | `Bsa_FltCellUnbalTmp` | `Bat80VCellDivTemperatureF` | **20.0 ℃ 이상** | **5000** | **5001 ms** | bit29 | **0 → 5000(V0.29)** |
| 30 | `Bsa_FltRly_Err` | — | (판정 없음) | — | — | bit30 | 차단 중(261220 이후) |
| 31 | `BSA_Prtct_FAULT15` | — | 예약 | — | — | bit31 | — |
| 32 | `Bsa_FltCellIR_OV` | — | (판정 없음) | — | — | bit32 | 차단 중(261220 이후) |
| 33 | `Bsa_FltOcTimer` | `Bat80VCurrentAsbF` | **480.0 A 이상 10 000 tick** | — | 10.000 s | bit33 | — |
| 34 | `Bsa_FltOcTime_min` | 진입 edge 횟수 | **60 s 고정 창 내 5 회 이상** | — | 5 회째 즉시 | bit34 | — |
| 35 | `BPA_FltISOSPI_Err` | `ltc_state` / `ltc_error_count` | (200 회 연속 실패) | — | — | bit35 | **V0.22 구현 → V0.23 비활성**(항상 0) |
| 36 | `Bsa_FltIMD_Err` | — | (판정 없음) | — | — | bit36 | 차단 중(261220 이후) |

- 코드 위치 : [DSP28x_Project.c:806](SysSoure/DSP28x_Project.c#L806) `Cal80VSysFaultCheck`. 팩 온도 [909](SysSoure/DSP28x_Project.c#L909)·[926](SysSoure/DSP28x_Project.c#L926), 셀 온도 [1034](SysSoure/DSP28x_Project.c#L1034)·[1050](SysSoure/DSP28x_Project.c#L1050)·[1066](SysSoure/DSP28x_Project.c#L1066), 반복전류 [1114](SysSoure/DSP28x_Project.c#L1114)·[1127](SysSoure/DSP28x_Project.c#L1127).
- 강제 0 항목 : No.23 [964-965](SysSoure/DSP28x_Project.c#L964-L965), No.32 [1104-1105](SysSoure/DSP28x_Project.c#L1104-L1105), No.36 [1163-1164](SysSoure/DSP28x_Project.c#L1163-L1164), No.35 [main.c:1541-1545](SysSoure/main.c#L1541-L1545) 주석.

---

## 5. 특수 판정 상세

### 5-1. No.33 최대 전류 시간 · No.34 최대 전류 반복

| 항목 | 동작 |
|---|---|
| No.33 | 480 A 이상이 **연속** 10 000 tick(10.000 s). 한 번이라도 아래로 내려가면 카운터 0 |
| No.34 | 전류가 480 A 미만 → 이상으로 올라서는 순간을 1 회로 계수. **첫 이벤트부터 60 s 고정 창**, 창 안 5 회째 즉시 SET. 창 만료 시 횟수 0 |

고정 창이므로 창 경계를 걸친 이벤트는 합산되지 않는다.

### 5-2. No.8 · 23 전류한계 초과

| 구분 | 값 | 상태 |
|---|---|---|
| 초과분 | `Bat80VUnbalCurrentF = 측정전류 − 연속한계` (충전 +, 방전 절대값) | `CalP56CurrentLimit` 100 ms ([BATAlgorithm.c:774-778](SysSoure/BATAlgorithm.c#L774-L778)) |
| No.8 경고 | 초과분 > 0 이 10.000 s 지속, 해소 즉시 해제 | 활성 ([DSP28x_Project.c:652-658](SysSoure/DSP28x_Project.c#L652-L658)) |
| No.23 차단 | 초과분 > 0 이 15.001 s 지속 | **차단 중**(261220 이후) |

### 5-3. 온도 입력 변수 산출

| 변수 | 산출 | 주기 |
|---|---|---|
| `Bat80VCellMaxTemperatureF` / `MinTemperatureF` / `DivTemperatureF` / `AgvTemperatureF` | NTC 22점(`Bat80VCellTemperatureF[0..21]`, 슬레이브별 11점)에서 최대·최소·(최대−최소)·평균 ([DSP28x_Project.c:394-428](SysSoure/DSP28x_Project.c#L394-L428)) | 300 ms |
| `Bat80VBATICTemperatureF` | LTC6804 Slave1 ITMP → `itmp/75 − 273 + Offset(0)` ([BAT_LTC6802.c:287-324](SysSoure/BAT_LTC6802.c#L287-L324)) | 약 60 ms, 1주기 지연 |

- 셀 평균온도 `Bat80VCellAgvTemperatureF` 는 261105 부터 보호 판정에 쓰이지 않는다. P56 전류제한 표 온도축·0x606 송신에는 계속 쓰인다.

---

## 6. 계층 검증 (Ver 0.29)

| 물리량 | 계층 | 판정 |
|---|---|:--:|
| 과전압 | 팩 경고 4.1300 → **셀 경고 4.1500 = 팩 차단 4.1500** → 셀 차단 4.2000 | 겹침 1 (의도) |
| 저전압 | 셀 경고 3.0000 → 팩 경고 2.9750 → **셀 차단 2.6500 = 팩 차단 2.6500** | 겹침 1 (의도) |
| 고온 | 팩 경고 47 → 팩 차단 52 → 셀 경고 55 → 셀 차단 60 | 수치 정상 — 단 **팩 = BATIC 다이, 셀 = NTC** 로 입력이 다르므로 계층은 수치 비교가 아닌 독립 2계통 |
| 저온 | 팩 경고 −20 → 셀 경고 −25 → 팩 차단 −27 → 셀 차단 −30 | 〃 |
| SOC | 경고 5 / 95 % → 차단 0 / 100 % | 정상 |
| 전류 | 경고 450 → 시간 480(10 s) → 반복 480(5 회/min) → 차단 505 A | 정상 |
| 전압 편차 | 경고 200 → 차단 400 mV (\|I\| ≤ 56 A · 2 s 유지 조건 공통) | 정상 |
| 온도 편차 | 경고 10 → 차단 20 ℃ (5 s) | 정상 |

---

## 7. 온도 보호 입력 신호 특성 (261105 검토)

판정식·히스테리시스·유지시간·카운터 포화 처리는 4계통(팩 고온/저온, 셀 고온/저온) 모두 정상이다. 입력 변수 쪽에서 확인된 사항:

| # | 계통 | 내용 | 영향 | 상태 |
|--:|---|---|---|---|
| 1 | 팩(BATIC) | 읽기 실패 처리가 두 가지 — 명령 쓰기 실패는 **이전값 유지**, 응답 읽기 실패는 **0 ℃** ([BAT_LTC6802.c:296-307](SysSoure/BAT_LTC6802.c#L296-L307)) | 0 ℃ 는 고온 해제 방향·저온 미달이라 오동작 없음. 일관성 확인 대상 | 확인 필요 |
| 2 | 팩(BATIC) | 원시값 0 → −273 ℃, 0xFFFF → +600.8 ℃. PEC 통과한 비정상 프레임 1개면 유지시간 0 이라 **1 ms 만에 차단 래치** | 셀 온도 차단은 V0.29 에서 5 s 를 둠. 팩 온도 차단에 같은 기준 적용 여부 | 결정 필요 |
| 3 | 팩(BATIC) | 실차 로그(260918) 0x602 BATIC_Temp 0x7FFF 포화 이력 — 원인 미규명 | 재현 시 고온 차단 즉시 성립 | 미해결 |
| 4 | 셀(NTC) | 변환식 ([BAT_LTC6802.c:673-685](SysSoure/BAT_LTC6802.c#L673-L685)) 0 V → +117.7 ℃, 3.0 V → −50.7 ℃. **NTC 단락은 고온 차단, 단선은 저온 차단**으로 5 s 뒤 래치. 센서 고장 플래그 없음 | 의도 여부 확인 | 확인 필요 |
| 5 | 셀(NTC) | isoSPI 읽기 실패 시 ADC 값 미갱신·에러 카운터만 증가 ([BAT_LTC6802.c:650-672](SysSoure/BAT_LTC6802.c#L650-L672)). 슬레이브 통신 단절 시 **온도 동결** → 온도 보호 정지. 이를 잡을 No.35 는 비활성 | 통신 안정화 후 No.35 원복 시점과 연계 | 대기 |
| 6 | 공통 | 순시 플래그 `BAT80VFaulBuftReg` 는 팩 고온/저온·셀 고온/저온 4건 미해제, 셀 온도편차만 해제 ([1079](SysSoure/DSP28x_Project.c#L1079)). 송신·판정에 미사용 | 동작 영향 없음 | 참고 |
| 7 | 공통 | `Bat80TemperatureMaxNum/MinNum` 은 0번 셀이 극값일 때 미갱신(표시용) | 동작 영향 없음 | 참고 |

---

## 8. R10 이후 펌웨어 변경 상세

### 8-1. 셀 전압편차 전류 게이트 (V0.24 · V0.25) — No.11 · 26

```c
if(CellDivGateHoldCnt == 0)        // |I| <= 56 A 가 2000 ms 유지된 뒤에만 판정
```
[DSP28x_Project.c:717](SysSoure/DSP28x_Project.c#L717) (경고) · [1014](SysSoure/DSP28x_Project.c#L1014) (차단), `C_CellVoltDIV_GateCurr 56.0` · `C_CellVoltDIV_GateHold 2000` ([parameter.h:475-476](SysInclude/parameter.h#L475-L476))

- 원인 : 슬레이브1·2 ADCV 개별 전송으로 3~4 ms 시차 → dV = dI × R_cell 가짜 편차.
- 보류 중 비트 유지, 래치된 차단은 FCU_RESET 으로만 해제. 근본 대책은 ADCV 브로드캐스트(배선 변경 필요).

### 8-2. 셀 온도 차단 유지시간 5 s (V0.29) — No.27 · 28 · 29

`C_CellTempOV/UN/DIV_FaultDelay` 0 → 5000 ([parameter.h:443-445](SysInclude/parameter.h#L443-L445)). 실제 5001 ms. 온도 순시 노이즈·슬레이브 샘플 시차 오차단 방지. 벤치 미검증.

### 8-3. No.35 ISOSPI_Err — V0.22 구현 → V0.23 비활성

`ltc_state==0 || ltc_error_count > 200` 판정을 V0.22 에서 구현했으나 간헐 펄스로 V0.23 에서 주석 처리 ([main.c:1541-1545](SysSoure/main.c#L1541-L1545)). 비트 항상 0. 0x608 `IsoSpiErr` 카운터 송신은 유지.

### 8-4. 팩 온도 판정 입력 BATIC 다이 온도 (261105, e68cf6b) — No.6 · 7 · 21 · 22

| 구분 | 변경 전 | 변경 후 |
|---|---|---|
| 입력 | `Bat80VCellAgvTemperatureF` (NTC 22점 평균) | `Bat80VBATICTemperatureF` (LTC6804 Slave1 다이 PTAT) |
| 임계·유지시간·히스테리시스 | 47/44.65 · −20/−19 · 52 · −27, 100 ms / 0 | **동일** |
| 의미 | 셀 평균 | 「팩 온도」= BMS 보드/IC 온도 (사용자 지시) |

- 버전은 **Ver 0.29 유지**(사용자 결정). 코드 TODO 태그 `261105_Note1, 0.30` 표기는 그대로.
- 셀 온도 보호(No.12~14, 27~29)는 NTC 기반 그대로. 입력 특성은 7 항.

---

## 9. 설정표(엑셀 R9) 개정 요청 사항

| # | 항목 | 설정표 | 구현 | 요청 |
|--:|---|---|---|---|
| 1 | 비교 조건 표기 | 「초과 / 미만」 | `>=` / `<=` **이상 / 이하**(경계 포함) | §2 를 「이상 / 이하」로 정정 (R10 §8-1) |
| 2 | 차단 지연 「즉시 = 0」 | 0 | 1 ms | 「즉시(1 ms 이내)」 (R10 §8-2) |
| 3 | No.8 해제 | 「0 Sec 미만」 | 초과 해소 시 즉시 | 표기 정정 (R10 §8-3) |
| 4 | 경고·차단 동일 지점 2건 | — | 팩 과전압 91.3 = 셀 경고 4.15, 저전압 셀 2.65 = 팩 58.3 | 의도됨, 이상 아님 (R10 §8-4) |
| 5 | **No.6 · 7 · 21 · 22 팩 온도 입력 정의** | 셀 평균온도 | **BATIC 다이 온도** | 입력 정의 개정 (8-4) |
| 6 | **No.27 · 28 · 29 셀 온도 차단 지연** | 즉시 0 | **5000 ms** | 지연 개정 (8-2) |
| 7 | **No.11 · 26 셀 전압편차 판정 조건** | 전류 조건 없음 | \|I\| ≤ 56 A · 2000 ms 유지 | 판정 조건 추가 (8-1) |
| 8 | **No.35 ISOSPI_Err** | Release/Effect 공란 | 비활성(항상 0) | 상태 기재 (8-3) |
| 9 | No.19 팩 과전압 차단 | 92.4 V (R9) | 91.3 V 유지 | 설계 결정, 설정표를 91.3 으로 정정 |

---

## 10. 시험 시 유의 사항

| # | 항목 | 내용 |
|--:|---|---|
| 1 | 경계값 인가 | 임계값을 정확히 인가하면 발생(이상/이하). 미발생 확인은 1 LSB 아래 |
| 2 | 경고 지연 | 조건 성립 후 정확히 100 ms 에 SET |
| 3 | 차단 지연 | 즉시 항목 1 ms, 셀 온도 3건 5001 ms |
| 4 | 경고 해제 | 지연 없이 즉시. 해제임계 부근 채터링 가능 |
| 5 | 중간 구간 | 발생·해제 임계 사이는 직전 상태 유지 |
| 6 | **팩 온도** | 시험 입력은 **BATIC 다이 온도**(0x602 D3 로 관측). 셀 NTC 만 바꿔서는 No.6/7/21/22 가 동작하지 않음 |
| 7 | **셀 온도** | Max/Min 갱신 300 ms, 원시 1순환 약 0.75 s. 램프 0.5 ℃/s 시 계단 약 0.15~0.4 ℃. 5 s 유지 확인 |
| 8 | 셀 전압편차 | \|I\| ≤ 56 A 로 2 s 이상 유지한 뒤 편차 인가 |
| 9 | No.34 | 고정 창 — 창 경계를 걸친 이벤트는 합산 안 됨 |
| 10 | 비활성 5건 | No.23 · 30 · 32 · 35 · 36 비트 강제 0. 시험 대상 제외 |
| 11 | 차단 복귀 | 자동 해제 없음. `Ifcu_BSAReset`(0x450) 또는 전원 재투입 |

---

## 11. 보호 설정 문서 변경 이력 (260727 → R11)

| 리비전 | 일자 | 항목 수 | 변경 요약 | 펌웨어 |
|---|---|:--:|---|---|
| 260727 | — | 36 | 기준 설정표 | — |
| R3 | 08-30 | 38 (W15/F23) | Warning 7건(SocH 95/92.15, Ov 90.86/88.1342, CellOv 4.15/4.12925, CellUnbalV 200/66.7 mV, 팩·셀 저온 경고 교체, VcuCan_Err Fault→Warning 10 CONT), Fault 8건(Oc 505, SocH 100, SocL 0, Uv 62.7, CellOv 4.20, CellUv 2.85, CellUnbalVlt 350 mV) + 차단 지연 즉시 0, 신규 3·삭제 1, 0x603 비트순 재배열 | V0.16 |
| R4 | 08-27 | 37 (W15/F22) | FltUv 58.3 V(2.65×22S), FltCellUv 2.65 V, FltCharCellUt 삭제, CellIR_OV·IMD_Err 2nd 이월. 폴트 No.16~34 = 0x603 비트 번호 | V0.16 |
| R5 | 08-27 | 37 | FltCellUnbalTmp 10→20 ℃ | V0.16 |
| R6 | 08-27 | 36 (W15/F21) | UnbalPwr 경고 10 s/폴트 15 s, OcTimer 10 s, OcTime_min 5회/min, Rly_Err 중복 삭제 | V0.16 |
| R7·R8 | 08-27 | — | MD 없음 | — |
| R9 | 09-01 | 36 | 18건 — WrnUv 65.45/68.7, FltUt −27 ℃「이하」, WrnCellUt 해제 −23.5, FltCellUnbalVlt 400 mV, No.23·30·32·36「261220 이후 반영」, No.35 공란, 시험방법 36항목, 온도 램프 ±1 ℃ 0.5 ℃/s | V0.19 (V0.20 편입). 팩 과전압 92.4 미반영 |
| R10 | 09-09 | 36 | 값 변경 없음 — V0.21 코드 역산 정밀 분석, §8 설정표 정정 요청 4건 | V0.21 (260914 대조 일치) |
| **R11** | **11-05** | 36 | 값 변경 없음 — **V0.29 코드 역산**. 팩 온도 입력 BATIC(261105), 셀 온도 차단 5 s(V0.29), 셀 전압편차 전류 게이트(V0.24/25), No.35 비활성(V0.23) 반영. 설정표 개정 요청 9건(§9), 온도 입력 특성 7건(§7) | **V0.29 (e68cf6b)** |

> 엑셀(`F:\…\04 보호설정\`)이 설정표 정본, R10·R11 은 코드 역산 문서. 관련 : `20261104_SW형상관리_변경이력_V0.15-V0.29_AI.md`, `10kWFCU_BAP2ndProtocol(20261104)R17.md`, `20261105_SW변경내역_V0.29_팩온도BATIC_AI.md`.

---

## 12. 근거 코드 위치

| 대상 | 위치 |
|---|---|
| 비교 매크로 | [DSP28x_Project.h:85-86](C2806Xinclude/DSP28x_Project.h#L85-L86) |
| 경고 판정 | [DSP28x_Project.c:477](SysSoure/DSP28x_Project.c#L477) `Cal80VSysAlarmtCheck` |
| 차단 판정 | [DSP28x_Project.c:806](SysSoure/DSP28x_Project.c#L806) `Cal80VSysFaultCheck` |
| 셀 온도 Max/Min/편차/평균 | [DSP28x_Project.c:394-428](SysSoure/DSP28x_Project.c#L394-L428) `Cal80VSysTemperatureHandle` |
| BATIC 다이 온도 취득 | [main.c:926-948](SysSoure/main.c#L926-L948), [BAT_LTC6802.c:287-324](SysSoure/BAT_LTC6802.c#L287-L324) |
| NTC 변환 | [BAT_LTC6802.c:629-694](SysSoure/BAT_LTC6802.c#L629-L694), 계수 [BAT_LTC6802.h:85-88](SysInclude/BAT_LTC6802.h#L85-L88) |
| 셀 온도 복사 (슬레이브→SysRegs) | [main.c:1737-1738](SysSoure/main.c#L1737-L1738) |
| 전류한계·초과분 | [BATAlgorithm.c:774-778](SysSoure/BATAlgorithm.c#L774-L778) `CalP56CurrentLimit` |
| 통신 끊김 | [main.c:1403-1414](SysSoure/main.c#L1403-L1414) |
| 판정 호출 | [main.c:1166-1177](SysSoure/main.c#L1166-L1177) |
| 설정값 | [parameter.h:401-498](SysInclude/parameter.h#L401-L498) — `//Fault Set Vaule` · `//Warning(Alarm) Set Vaule` 절 |
