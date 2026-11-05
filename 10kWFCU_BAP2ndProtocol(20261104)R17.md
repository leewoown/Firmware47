# 통신 규약 변경사항 정리 (`10kWFCU_BAP2ndProtocol` R9 ~ R16 / H13 ~ H16)

- **제품/시스템**: 현대 10kW 수소연료전지(FC) 지게차 80V 보조배터리 Pack BMS · FCU ↔ BMS CAN
- **작성일**: 2026-11-04 · **작성**: leewoowon (Note1)
- **기준 펌웨어**: V0.29 (`e68cf6b`, 2026-11-05 — Product_Version 29 유지), 0x600 `SW_Ver` = 29 (갱신 2026-11-05)
- **원본 문서(프로젝트 루트)**: `10kWFCU_BAP2ndProtocol(…)R9 ~ R16`, `H13 ~ H16`, `…_R9-R11_변경이력.md`
- **문서 구분**: `R` = 당사 내부 전체본(0x608~0x60A 진단 신호 전개), `H` = **고객 제출본**(0x608~0x60A 는 `BMS_Debugging1~3` Undisclosed)
- **물리계층**: CAN 2.0A 11-bit · 500 kbps · Intel · DLC 8 · SJW 4TQ(V0.27~)
- **관련 문서**: `20261104_SW형상관리_변경이력_V0.15-V0.29_AI.md`, `10KWFCUBAS_PrtotectSet(261105)R11.md`

---

## 1. 리비전별 변경 이력

| 리비전 | 일자 | 변경 요약 | 펌웨어 |
|---|---|---|---|
| **R9** | 08-09 | 1차년도 제품규격서 원복본(NCM/LFP 시트) | V0.15 |
| **R10** | 08-27 | 0x603 Protection 비트명을 `SystemProtect_BIT` 와 정합, **신규 4비트** bit33~36(PackOcTime_Err/PrtcOcEvent_Err/PackISO_ERR/PackIMD_ERR), bit31 `FAULT15` 예약화(CAN 타임아웃 보호 제외) | V0.16 |
| **R11** | 08-27 | R9 대비 **동일 43/필드 13/명칭 17/신규 4/삭제 0**. LFP 시트 삭제. 0x600 `BSA_Type` 값표(Development/Production)·`SW_Ver` Factor 1·Max 255·`Normal_Volt` 80.9. 0x603 보호비트 17건 Pack/Cell 명칭 체계. **0x604 충·방전 리미트 kW→A, Unsigned→Signed, 방전 음수(−500~−10)**. 0x608 카운터 16 bit 재배치(CT_Rx 16, VCU_Rx 32, Slave1/2_Err 48/56) | V0.16 |
| **R12** | 09-01 | 0x609 `BMS_BATIC_Temp` 신규(bit0~15), `Debugging1` 48 bit, 0x60A `Debugging2` 삭제 → 셀 전압/온도 Mux 신규(3셀/프레임, Mux 태그 미설정 미해결) | — |
| **R13** | 09-01 | 0x609 **표준 Multiplexed 전개**(CellMux + CellVolt00~21 m0~7 / CellTemp00~21 m8~15), **`BMS_BATIC_Temp` → 0x602 bit48**, 0x60A Debugging1 64 bit, 0x608 StartBit 수식 잔존 정정 → 16 bit×3 + 8 bit×2 | V0.17 |
| **R14** | 09-10 | 0x608 **8 bit×4(CANRx/CT_Rx/VCU_Rx/`SpiTimeout` 신규) + 예약 16 + `IsoSpiErr` 16 bit**(Slave1/2_Err 대체), 0x603 `PackISO_ERR` 판정 구현. FCU DBC 갱신 필요 | V0.22 |
| **R15** | 09-10 | 0x608 byte4 `NvrSRStatus`(0xFF=무응답), byte5 `NvrOk`(0 미실행/1 정상/2 실패) — 예약 자리 채움, R14 파서 호환 | V0.22/V0.23 |
| **R16** | 10-26 | 0x60A **모니터링 4신호 전개**(`TimerPrd` 24 bit / `ClkSrcFb` 8 bit / `PrdTempLpf` / `BATIC_TempRaw`) — 당사 내부 전용, H16 은 Undisclosed 유지. `PackISO_ERR` **판정 비활성** 정정, `IsoSpiErr` Comment 정정. 물리계층: **SJW 1→4TQ**(FCU 변경 불필요), **클럭 XTAL 20 MHz**. `SW_Ver` 28 | V0.27·V0.28 |
| H13~H16 | 09-01 ~ 10-26 | 고객 제출본 — 0x608/0x609/0x60A `BMS_Debugging1~3`(Undisclosed). 74 시그널/12 메시지 | — |

---

## 2. 메시지별 현행 배치 (R16 기준)

| ID | 방향 | 주기 | 내용 | 최종 변경 |
|---|---|---|---|---|
| 0x400 | FCU→BMS | — | 수동 SOC 설정 등 명령 | R9 |
| 0x450 | FCU→BMS | — | FCU 상태/명령 (통신 끊김 판정 기준) | R9 |
| 0x600 | BMS→FCU | 10 ms | 상태·`BSA_Type`·`SW_Ver`·`Normal_Volt` 80.9 | R11 |
| 0x601 | BMS→FCU | 10 ms | 팩 전압·전류·SOC | R9 |
| 0x602 | BMS→FCU | — | 온도 · D3 `BMS_BATIC_Temp`(bit48) | R13 |
| 0x603 | BMS→FCU | — | Warn 15 bit · Protect 21 bit(bit16~36), `PackISO_ERR` 항상 0 | R10/R16 |
| 0x604 | BMS→FCU | — | 충·방전 리미트 Signed A(충전 +, 방전 −), ±0.5 반올림 | R11 |
| 0x608 | BMS→내부 | — | byte0~2 카운터 8 bit, byte3 `SpiTimeout`, byte4 `NvrSRStatus`, byte5 `NvrOk`, byte6~7 `IsoSpiErr` | R15 |
| 0x609 | BMS→내부 | — | CellMux 0~7 셀 전압 / 8~15 셀 온도 (3셀/프레임) | R13 |
| 0x60A | BMS→내부 | — | `TimerPrd`/`ClkSrcFb`/`PrdTempLpf`/`BATIC_TempRaw` 모니터링(임시) | R16 |

---

## 3. 현 펌웨어(V0.29) 와의 정합

- 0x450 · 0x600~0x609 파싱은 **R15 이후 변경 없음**(R16 은 0x60A 내부 모니터링 + 문서 정정). V0.29(261105 편입분 포함)는 CAN 변경 없음(0x600 `SW_Ver` 송신값 29). 단 261105 부터 0x603 PackTemp_OV/UN 경고·차단 비트의 판정 입력이 0x602 D3 `BMS_BATIC_Temp` 와 같은 BATIC 온도임.
- 고객(FCU) DBC 는 **R14/R15 (0x608 배치)** 까지 갱신 필요, R16 0x60A 는 불필요(고객 Undisclosed).
- `PackISO_ERR`(bit35)는 **항상 0**(판정 비활성) — 통신 안정화 후 원복 예정.
- SJW 4TQ 는 BMS 측 수신 허용폭 확대이며 FCU 설정 변경 불필요.

---

## 4. 미해결·이월 항목

| # | 항목 | 상태 |
|---:|---|---|
| 1 | 0x60A 모니터링(V0.27~) 출하 빌드 원복 여부 — 고객 DBC 협의 | 미결 |
| 2 | 0x602 `BMS_BATIC_Temp` 실차 로그 0x7FFF 무효 재오픈(261017) — Slave1 만 읽고 송신 뒤 갱신(1주기 지연) | 미해결 |
| 3 | `PackISO_ERR` 판정 원복(V0.23 비활성) 시점 — 통신 안정화 확인 후 | 대기 |
| 4 | R16 → 고객 제출 시 H17 발행 및 DBC 전달(0x608 R14/R15 배치) | 대기 |
| 5 | `InitECan()` 1 ms ISR 말미 활성(V0.28) 사유 미기재 — CAN 동작 영향 확인 | 확인 필요 |
