# CAN RX 개선 — F28069 Pack BMS (V0.30)

- **제품/시스템**: 현대 10kW 수소연료전지(FC) Pack BMS · F28069 (80V, 22S1P)
- **버전**: V0.29 → **V0.30** (Product_Type=0 시험 / Product_Version=30)
- **작성일**: 2026-11-05
- **작성자**: leewoowon (Note1)
- **기준 커밋**: a047c5e (V0.29) → 본 버전 커밋 (V0.30, 2026-11-05)
- **변경 근거**: 261030 CAN 로그(BLF) 전수 분석 + 261023 TSMaster 관측 — CAN 수신 프레임 18.4 % 무음 유실 확인
- **검증상태**: 미검증 (벤치 시험 예정)

---

## 1. 요약

CAN 수신 ISR(`ISR_CANRXINTA`)이 수신 프레임을 상시 유실하던 결함 3건을 수정했다.
`CANRMP` · `CANGIF0` 가 write-1-to-clear 레지스터인데 **비트필드 대입 / 통째 되쓰기** 로 코딩되어 32 bit read-modify-write 로 컴파일되었고, 그 결과 처리 중 도착한 프레임의 pending 플래그와 인터럽트 플래그가 함께 지워졌다.
판정 로직 · 보호 로직 · CAN 송신 · 통신규약 비트 배치는 **변경하지 않는다.**

---

## 2. 결함 분석 (측정 근거)

### 2-1. 측정 결과 — 261030 로그

대상 : `2026_10_30_10_50_12_5Ton.blf` (10:50:05 ~ 12:26:23, 5,770.6 s, 5,000,938 프레임)

| 항목 | 버스 실측 | BMS 자체 카운트(0x608) | 손실 |
|---|---:|---:|---:|
| 0x3C5 (80V 전류센서) | 564,141 | 460,448 | **−18.4 %** |
| 0x450 (FCU 명령) | 58,363 | 44,173 | **−24.3 %** |
| 전체 RX | 622,504 | 504,621 | −18.9 % |

- `CAN_ERROR` / `CAN_ERROR_EXT` **0 건** — 버스에 활성 에러 프레임 없음
- 0x3C5 프레임 간격 577,031 개 중 9.0~11.0 ms 밖 **0 개** — 버스 교란·재전송 흔적 없음
- 600 s 구간별 손실률 17.4 ~ 19.3 % — **전 구간 균일, 온도·시간·운전상태 무관**
- 정상 100 ms 윈도 56,410 개 중 **43.8 %** 에서 1 건 이상 누락

### 2-2. 비트 에러가 아님 (판별 근거)

손실이 랜덤 비트 에러라면 윈도당 수신 수는 이항분포(p=0.816, n=10)를 따라야 한다.

| 윈도 유형 | 이항분포 예상 | 실측 |
|---|---:|---:|
| 10 건 전부 수신 | 7,390 | **31,675** |
| 10 건 전부 누락 | 0.003 | **4,511** |

"전부 누락" 이 예상치의 약 180 만 배다. 랜덤 손실이 아니라 **메일박스가 통째로 묶이는 구조적 결함**이다.
또한 `CANRx` 증분 = `CT_Rx` + `VCU_Rx` 증분 = **514,079 로 완전 일치** — 51 만 회 ISR 진입에서 두 메일박스를 함께 처리한 경우가 0 회. 261023 TSMaster 스냅샷(V0.27)에서도 `CT 188 + VCU 39 − 201 = CANRx 26` 으로 동일 서명 확인.

### 2-3. 메커니즘

1. **`CANRMP.bit.RMPn = 1`** — write-1-to-clear 레지스터에 대한 비트필드 대입은 32 bit read-modify-write 로 컴파일된다. 읽는 순간 1 이던 **다른 메일박스의 RMP 까지 1 로 되써져 함께 클리어**된다. 해당 프레임은 "읽은 것" 으로 처리되고 데이터는 복사되지 않는다.
2. **`CANGIF0.all = CANGIF0.all`** — ISR 수행 중 새로 세워진 GMIF0 까지 지운다. 이때 **RMP 는 1 로 남는다.** eCAN 은 RMP 의 0→1 전이에서만 GMIF0 를 세우므로, RMP 가 이미 1 인 메일박스에 이후 프레임이 들어와도 **인터럽트가 재발생하지 않는다.** 그 메일박스는 다른 ID 의 인터럽트가 ISR 을 깨울 때까지 묶인다.
3. **OPC = 0 (덮어쓰기 허용)** — 묶인 동안 도착한 프레임이 앞 프레임 위에 조용히 덮어쓰기된다. `CANRML` 을 감시하지 않아 유실 사실이 기록되지 않는다. 100 ms 에 10 통이 와도 마지막 1 통만 남는다.

### 2-4. 고객 영향

0x450 연속 미수신 런이 10 회(1 초) 이상인 경우 **64 건** → `SysCanRxCount >= 10` 조건 충족.
0x603 D0 bit14 `PackFcu_CANErr` 가 실제로 **88 개 구간 / 2,790 프레임** 발생 (최장 1,140 ms, 기동 직후).

---

## 3. 변경 상세

### 3-1. main.c — `ISR_CANRXINTA` 구조 변경

```c
#if DebugBoardMode != 0
#define C_RxMboxMask    0x0000FFFFUL
#else
#define C_RxMboxMask    0x0000000FUL
#endif

interrupt void ISR_CANRXINTA(void)
{
    Uint16 RxScanGuard = 0U;

    while (((ECanaRegs.CANRMP.all & C_RxMboxMask) != 0UL) && (RxScanGuard++ < 8U))
    {
        if(ECanaRegs.CANRMP.bit.RMP0==1)
        {
            if(ECanaMboxes.MBOX0.MSGID.bit.STDMSGID==0x3C5)
            {
                CANARegs.MailBoxRxCount++;
                if(CANARegs.MailBoxRxCount>200){CANARegs.MailBoxRxCount=0;}
                CANARegs.MailBox0RxCount++;
                if(CANARegs.MailBox0RxCount>200){CANARegs.MailBox0RxCount=0;}
                /* 기존 데이터 복사 그대로 */
            }
            ECanaRegs.CANRMP.all = 0x00000001UL;   // TODO : [검증] 261105_Note1, 0.30 해당 비트만 클리어
        }
        /* MBOX1 / MBOX2 / MBOX3 — 본문 그대로, 클리어 한 줄만 교체 */
    }
    /* TODO : [검증] 261105_Note1, 0.30 CANGIF0/CANGIF1 통째 되쓰기 삭제 */
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP9;
}
```

변경점 4 가지

| # | 내용 |
|---:|---|
| 1 | `CANRMP.bit.RMPn = 1` → `CANRMP.all = (1UL<<n)` (4 곳 : 1852 · 1864 · 1878 · 1891) |
| 2 | `CANGIF0.all = CANGIF0.all` / `CANGIF1.all = CANGIF1.all` **삭제** (2043 · 2044) |
| 3 | `if(GMIF0==1)` 1 회 처리 → `while(RMP pending)` 루프. ISR 을 나갈 때 미처리 메일박스를 남기지 않음 |
| 4 | `MailBoxRxCount++` 를 ISR 진입부 → 각 메일박스 ID 일치 블록 안으로 이동 |

메일박스별 클리어 값

```c
ECanaRegs.CANRMP.all = 0x00000001UL;   // MBOX0 : 0x3C5
ECanaRegs.CANRMP.all = 0x00000002UL;   // MBOX1 : 0x3C3
ECanaRegs.CANRMP.all = 0x00000004UL;   // MBOX2 : 0x450
ECanaRegs.CANRMP.all = 0x00000008UL;   // MBOX3 : 0x400
```

`RxScanGuard` 는 안전장치다. 정상 부하(약 110 프레임/s)에서는 2 회를 넘지 않는다.
RMP 를 올바로 내리면 GMIF0 는 자동 해제되고, 루프 도중 도착분은 RMP 0→1 전이로 GMIF0 를 다시 세우므로 ISR 을 나가도 PIE 가 즉시 재진입시킨다.

### 3-2. main.c — DebugBoardMode 블록 (MBOX4~15)

`ECanaRegs.CANRMP.bit.RMPn = 1;` → `ECanaRegs.CANRMP.all = (1UL << n);` 12 곳 기계적 치환.
현재 `DebugBoardMode = 0` 이라 컴파일되지 않으나, 모사장치 시험 시 동일 결함이 재현되므로 함께 수정한다.

### 3-3. parameter.h — 버전

```c
//#define     Product_Version                    29   // TODO : [변경] 261030_Note1, 0.29 ...
#define     Product_Version                      30   // TODO : [변경] 261105_Note1, 0.30 Product_Version 29->30 (CAN 수신 ISR pending 플래그 처리 수정)
```

---

## 4. 범위 밖 (변경하지 않음)

| 항목 | 상태 | 사유 |
|---|---|---|
| `CANOPC` (덮어쓰기 보호) | 0 유지 | 전류·명령은 최신값이 맞음. 필요한 것은 유실 "기록" 이지 덮어쓰기 금지가 아님 |
| `CANRML` 유실 카운터 | 미반영 | 재발 감시용. 차기 판(V0.31) 에서 0x60A 에 적재 예정 |
| `CANATX` TA31 비지웨이트 / `CANWatchDog` 미초기화 | 미반영 | 송신 측 별건. 0x608 미송신 694 건(최대 600 ms 갭)의 원인으로 추정 |
| `CANES` / `CANREC` / `CANTEC` 감시 | 미반영 | RX Error 카운트 규명용 별건 |
| 비트타이밍 `SAM=1` (BRP=4, TI 사양 밖) | 미반영 | 금번 결함의 원인 아님. 에러 프레임 재측정 후 판단 |
| GPIO30(CANRXA) 입력 퀄리피케이션 | 미반영 | 상동 |
| 보호 로직 · SOC · 릴레이 시퀀스 · CAN 송신 | 변경 없음 | — |
| 0x608 비트 배치 | 변경 없음 | FCU DBC 변경 불필요 |

---

## 5. 변경 파일

| 파일 | 변경 |
|---|---|
| `SysSoure/main.c` | `ISR_CANRXINTA` — RMP 비트별 클리어 4 곳, CANGIF0/1 되쓰기 삭제 2 줄, pending 루프화, `MailBoxRxCount` 위치 이동. DebugBoardMode 블록 12 곳 치환 |
| `SysInclude/parameter.h` | `Product_Version` 29 → 30 |

---

## 6. 검증 계획

TSMaster 트레이스 화면만으로 판정 가능하다. 커서 두 개를 연속 리셋 지점에 놓고 Δt 를 읽는다.

| # | 항목 | 현재 (V0.29) | 합격 기준 |
|---:|---|---|---|
| 1 | `BMS CT RxCount` 톱니 1 주기 | 약 2.4 s | **2.01 s ± 0.02** |
| 2 | `BMS CT RxCount` 1 초당 증가 | 약 82~84 | **100** |
| 3 | `BMS VCU RxCount` 톱니 1 주기 | 약 26 s | **20.1 s ± 0.2** |
| 4 | `BMS VCU RxCount` 1 초당 증가 | 약 7.6 | **10** |
| 5 | `BSA Alarm PackFcu_CANErr` (0x603 bit14) | 96 분간 88 회 | **0 회** |
| 6 | BLF 재측정 — 0x3C5 버스 건수 vs `CT_Rx` 증가분 | −18.4 % | **±0.1 % 이내** |
| 7 | 0x400 수동 SOC 설정 명령 1 회 송신 | 유실 가능 | 1 회 송신에 1 회 반영 |
| 8 | 릴레이 투입·차단 전환 구간 | 손실률 불변 | 손실 없음 유지 |

> 7 번은 1 회성 명령이라 기존 결함에서 영구 유실 위험이 가장 컸던 항목이다. 반드시 포함한다.

---

## 7. 주의 / 잔여

| # | 항목 |
|---:|---|
| 1 | `MailBoxRxCount`(0x608 byte0 `CANRx`) 의미가 "ISR 진입 수" → "수신 프레임 수" 로 바뀐다. 증가율이 약 90/s → **110/s** 로 오르는 것은 정상이다. 통신규약 R14 의 "CANRx = 전체 CAN 수신" 정의와 일치하며, 비트 배치는 그대로이므로 **FCU DBC 변경 불필요**. 규약서 R18 에서 문구만 정정 |
| 2 | 0x3C3(12V 전류센서) · 0x400(NVR) 이 261030 로그 96 분간 버스에 **전혀 없었다.** MBOX1 · MBOX3 미동작 — 의도된 미사용인지 상대 노드 미동작인지 확인 필요 |
| 3 | `MailBox3RxCount` 포화값만 3000 으로 다른 카운터(200)와 다르다. 0x608 은 8 bit 만 송신하므로 표시가 잘린다. 차기 판에서 200 으로 통일 검토 |
| 4 | RX Error 카운트 증가 건은 **별건**이다. 261030 로그에 에러 프레임 객체가 0 건이었으나 Tosun 에러 프레임 로깅이 꺼져 있었을 가능성이 있다. 재측정 시 **에러 프레임 로깅 활성화** 필요 |
| 5 | 0x608 자체도 694 건(1.2 %) 미송신 · 최대 600 ms 갭이 있어 진단 사각이 존재한다. 송신 측 별건(4 항 범위 밖)에서 처리 |
