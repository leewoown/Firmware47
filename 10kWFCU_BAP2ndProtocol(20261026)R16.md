# 10kWFCU BAP2nd Protocol — R16 (2026-10-26)

> **문서 버전:** R16
> **양식:** 10kWFCU_BAP2ndProtocol R32 준용 · **물리계층:** CAN 2.0A Standard(11-bit ID) · 500kbps · LSB=intel · DLC 8byte
> **기준 펌웨어:** 47 HDFC 10kW NCM Pack BMS (F28069) — main.c 261026 반영 (VER 0.28 = Product_Type 0 / Product_Version 28)
> **검증:** 127 시그널 / 12 메시지, StartBit·Length·겹침 오류 **0건** · 0x608·0x60A 는 64bit 전부 사용(미사용 비트 없음)

---

## 📌 R15 → R16 변경사항

| 구분 | ID | 항목 | R15 | R16 |
|---|---|---|---|---|
| 변경 | 0x60A | `BMS_Debugging1` | 64bit 예약(전 바이트 0) | **모니터링 4신호 전개** — `BMS_TimerPrd`(bit0~23) / `BMS_ClkSrcFb`(bit24~31) / `BMS_PrdTempLpf`(bit32~47) / `BMS_BATIC_TempRaw`(bit48~63). **임시 전용** |
| 정정 | 0x603 | `BSA_Prtct_PackISO_ERR` (bit35) | "[R14] 판정 구현" | **판정 비활성** — 260910(V0.22) 세트 로직 주석 처리, 항상 0(Nor). 통신 안정화 후 원복 예정 |
| 정정 | 0x608 | `BMS_IsoSpiErr` Comment | "200 초과 시 0x603 PackISO_ERR 세트" | PackISO_ERR 연동 없음(판정 비활성). 카운터 배치·값은 동일 |
| 물리계층 | — | CAN 비트타이밍 SJW | 1TQ | **4TQ** (V0.27, `F2806x_ECan.c`) — 비트레이트 500kbps·샘플점 불변, **FCU 설정 변경 불필요** |
| 물리계층 | — | MCU 클럭 소스 | INTOSC1(내부 RC 10MHz)×PLL = 80MHz | **외부 XTAL 20MHz**×PLL = 80MHz (V0.28). 미발진 시 INTOSC1 폴백 + Timer0 PRD 온도 보정(V0.27) |
| 값 | 0x600 | `BSA_Type` / `BSA_SW_Ver` 현재 송신값 | 0 / 22 | 0 / **28** |

### 변경 사유

R15(V0.22) 이후 V0.28 까지 **CAN 프레임 배치가 바뀐 것은 0x60A 한 건**이다. 나머지는 문서 정정과
물리계층(클럭·비트타이밍) 변경이며, **0x450 · 0x600~0x609 의 파싱은 R15 와 동일**하다.

#### (1) 0x60A — Timer0 PRD · 클럭 소스 모니터링 (V0.27 → V0.28)

F28069 는 V0.26 까지 내부 RC 발진기(INTOSC1)×PLL 로 80MHz 를 만들었다. RC 발진기는 온도에 따라
주파수가 변해(실측 BATIC 16.1℃ 80.04MHz → 35.3℃ 80.73MHz, **+0.86%**) 1ms 틱(Timer0)과 CAN 비트레이트가
함께 흔들렸고, 10/100/1000ms 송신 주기가 온도에 따라 ±0.5% 변동했다.

- **V0.27(261023)** : 임시 대책으로 BATIC 다이온도를 CPU 온도 대리값으로 써서 Timer0 PRD 를 1초마다 보정
  (`TimerPrdTempCompHandle()`), CAN SJW 를 1→4TQ 로 넓힘. 보정 상태를 디버거 없이 보기 위해
  **예약(0)이던 0x60A 를 모니터링용으로 임시 전용**했다.
- **V0.28(261026)** : 근본 대책으로 **외부 크리스털 20MHz 로 클럭 소스 전환**. 크리스털 미발진 시 MCU 의
  MCD(Missing Clock Detect)가 INTOSC1 로 되돌리는데, 이를 `OSCCLKSRCSEL==0` 로 판정해 `ClkSrcFb` 에 기록하고
  **폴백일 때만** V0.27 온도 보정을 돌린다. XTAL 정상이면 PRD 는 80000 고정. `ClkSrcFb` 를 0x60A byte3 에 실었다.

> ⚠️ 0x60A 는 **당사 내부 진단 임시 전용**이다. 고객 제출본(H16)에서는 종전대로 `BMS_Debugging3`(Undisclosed)
> 로 두며, FCU DBC 갱신은 **불필요**하다. 당사 내부 DBC 만 4신호로 전개한다.

##### 0x60A 시그널 배치

| bit | byte | 길이 | 시그널 | 워드 위치 | 펌웨어 소스 | Factor·단위 | 정상값 |
|---|---|---|---|---|---|---|---|
| 0~23 | **0~2** | 24 | `BMS_TimerPrd` | `D0` 전체 + `D1` 하위 | `CpuTimer0Regs.PRD.all` — byte0~1 = `PRD & 0xFFFF`, byte2 = `PRD >> 16` | 1 tick (80MHz, 80000 = 1.000ms) | **XTAL: 80000 고정** / 폴백: 80040×(1+449e-6×(T−16.1)) |
| 24~31 | **3** | 8 | `BMS_ClkSrcFb` | `D1` 상위 | `SysRegs.BAT80VStateReg.bit.ClkSrcFb` (`OSCCLKSRCSEL==0` → 1) | - | **0** |
| 32~47 | **4~5** | 16 | `BMS_PrdTempLpf` | `D2` | `(int16)(TimerPrdTempLpf × 10)` — 1차 저역필터 온도(LPF gain 0.1, 1s) | 0.1℃ Signed | 폴백 시 BATIC 온도 추종 / XTAL 정상 시 **161(16.1℃) 고정** |
| 48~63 | **6~7** | 16 | `BMS_BATIC_TempRaw` | `D3` | `(int16)(SysRegs.Bat80VBATICTemperatureF × 10)` — 필터 전 원시값 | 0.1℃ Signed | 0x602 `BMS_BATIC_Temp` 와 동일, **0 = 읽기 실패** |

##### 펌웨어 구현 (`main.c`, 100ms 주기 case 35)

```c
CANATX(0x60A,8,
       (unsigned int)(CpuTimer0Regs.PRD.all & 0xFFFF),                                              /* byte0~1 PRD low            */
       (unsigned int)((SysRegs.BAT80VStateReg.bit.ClkSrcFb << 8) | (CpuTimer0Regs.PRD.all >> 16)),  /* byte2 PRD high, byte3 ClkSrcFb */
       (unsigned int)(int16)(TimerPrdTempLpf * 10),                                                  /* byte4~5 filtered temp 0.1℃ */
       (unsigned int)(int16)(SysRegs.Bat80VBATICTemperatureF * 10));                                 /* byte6~7 BATIC raw temp 0.1℃ */
```

> byte2 는 `PRD >> 16` 로 PRD 가 65536~131071 범위인 동안 항상 1 이다. byte0~2 를 24bit intel 로 읽으면 PRD 원값이 된다.

##### Value Table — `BMS_ClkSrcFb` (byte3)

| 값 | 약어 | 의미 | 펌웨어 동작 |
|---|---|---|---|
| `0x0` | **XTAL** | 외부 크리스털 20MHz 정상 발진 | PRD = 80000 고정(`C_TimerPrdXtal`), 온도 보정 OFF |
| `0x1` | **INTOSC1_FB** | 크리스털 미발진 → MCD 가 INTOSC1 로 폴백 | PRD = 80040 기준 온도 보정 ON(`C_TimerPrdBase`, k=449ppm/℃) |

##### 판독 예시

정상(XTAL) — 페이로드 `80 38 01 00 A1 00 F5 00`

| byte | 값(hex) | 해석 |
|---|---|---|
| 0~2 | 80 38 01 | `BMS_TimerPrd` = 0x013880 = **80000** → XTAL 기준 1.000ms |
| 3 | 00 | `BMS_ClkSrcFb` = 0 → **XTAL 정상** |
| 4~5 | A1 00 | `BMS_PrdTempLpf` = 161 → 16.1℃ (초기값 고정, 보정 미동작) |
| 6~7 | F5 00 | `BMS_BATIC_TempRaw` = 245 → 24.5℃ |

폴백(INTOSC1) — 페이로드 `53 3B 01 01 5F 01 61 01`

| byte | 값(hex) | 해석 |
|---|---|---|
| 0~2 | 53 3B 01 | `BMS_TimerPrd` = 0x013B53 = **80723** → 35.1℃ 보정값 |
| 3 | 01 | `BMS_ClkSrcFb` = 1 → **크리스털 미발진, INTOSC1 폴백** |
| 4~5 | 5F 01 | `BMS_PrdTempLpf` = 351 → 35.1℃ (필터 온도 추종 중) |
| 6~7 | 61 01 | `BMS_BATIC_TempRaw` = 353 → 35.3℃ |

**이상 판정 기준**

| 관측 | 의미 | 조치 |
|---|---|---|
| byte3 = 1 | 크리스털 미발진 → INTOSC1 폴백 중 | X1/X2·부하 커패시터·크리스털 실장 점검. CAN 통신은 PRD 보정 + SJW 4TQ 로 유지됨 |
| byte3 = 0 이고 byte0~2 ≠ 80000 | XTAL 모드에서 PRD 변경 — 비정상 | 펌웨어 확인 (`C_TimerPrdXtal`) |
| byte3 = 1 이고 byte4~5 = 161 고정 | 폴백인데 필터 온도 갱신 없음 | BATIC 온도 읽기 실패(byte6~7 = 0) 여부 확인, 0x608 `BMS_IsoSpiErr` 병행 확인 |
| byte6~7 = 0 | BATIC 다이온도 읽기 실패(SPI 에러) | 0x608 byte3·byte6~7 과 함께 원인 판별 |

#### (2) 0x603 bit35 `BSA_Prtct_PackISO_ERR` — 문서 정정

R14/R15 는 "판정 구현(`ltc_state==0` 또는 `ltc_error_count>200`)" 으로 기재했으나, **같은 날(260910, V0.22)
BATIC 통신 원인 규명 중 폴트 개입이 절연시험을 방해**해 세트 로직을 주석 처리했다(`main.c`). 비트 정의
(`FaultReg` bit19 → CAN35)는 유지되고 **세트하는 곳이 없어 값은 항상 0(Nor)** 이다. 통신 안정화 후 원복 예정이며,
isoSPI 진단은 0x608 byte6~7 `BMS_IsoSpiErr` 로 계속 가능하다.

#### (3) 물리계층 — CAN SJW 4TQ · 클럭 소스 XTAL

`F2806x_ECan.c` 비트타이밍(eCAN 클럭 40MHz 기준): BRPREG 3 · TSEG1REG 13 · TSEG2REG 4 · **SJWREG 3** → 20TQ/bit,
**500kbps**, 샘플점 75%. V0.27 에서 SJW 만 1→4TQ 로 넓혔다(재동기 허용폭 ±0.25% → ±0.98%, 코드 주석 기준).
비트레이트와 샘플점은 그대로이므로 **FCU 측 CAN 설정 변경은 없다.**

V0.28 클럭 소스 전환으로 CAN 비트레이트와 송신 주기는 크리스털 정밀도를 따른다. 함께 V0.27 에서
1000ms 카운터 off-by-one(1001틱)을 고쳐 0x600 주기가 규약값 1000ms 와 일치한다.

#### (4) 기타

- 0x600 `BSA_Type`/`BSA_SW_Ver` 는 `parameter.h` 의 `Product_Type`(0 = 시험) / `Product_Version`(28) 을 그대로 송신한다.
- `ClkSrcFb` 는 `BAT80VStateReg` bit16 으로 정의되어 있으나 0x602 D3 는 R13 이후 `BMS_BATIC_Temp` 이므로
  **0x602 로는 송신되지 않는다.** 규약 반영 여부는 협의 후 결정하며, 현재는 0x60A byte3 로만 관측한다.

---

## 📌 R14 → R15 변경사항

| 구분 | ID | 항목 | R14 | R15 |
|---|---|---|---|---|
| 신규 | 0x608 | `BMS_NvrSRStatus` | byte4 예약(0) | **bit32~39 (byte4)** — NVRAM 상태 레지스터 원본 |
| 신규 | 0x608 | `BMS_NvrOk` | byte5 예약(0) | **bit40~47 (byte5)** — NVRAM 부팅 자체진단 결과 |

### 변경 사유

R14 에서 0x608 의 **byte4~5 를 예약(0)** 으로 남겨 두었다. 260910 BATIC 통신 장애 추적 과정에서
**NVRAM 무응답**(`BMS_SpiTimeout` 이 10 으로 관측)이 드러났고, 이는 부팅 중 `NVR_Init()` /
`NVRAM_SelfTest()` 가 SPI 대기 루프에서 멈춰 `main()` 의 `while(1)` 진입 자체를 막은 원인이었다.

NVRAM 이상은 **SOC 저장 실패**로 이어지므로 디버거 없이 상시 관측할 수단이 필요하다.
펌웨어에 이미 부팅 진단값 두 개(`NVRAllRegs.SRStatus` / `NVRAllRegs.NvrOk`)가 정의되어 있어,
이를 예약 자리에 그대로 배치한다.

- `BMS_NvrSRStatus` : NVRAM 상태 레지스터 원본. **0xFF = 칩 무응답**, 0x00 = MISO Low 고착,
  bit3:2 = BP(쓰기보호) 비트. `NVR_UnLock()` 수행 후 값이 기록된다.
- `BMS_NvrOk` : 부팅 1회 write→read 왕복 진단. **1 = 일치(정상)**, 0 = 실패.

`BMS_SpiTimeout`(byte3) 과 함께 보면 **"SPI 계층 문제인지 / NVRAM 칩 무응답인지"** 가 갈린다.

> ⚠️ 두 값은 `NVR_Init()` / `NVRAM_SelfTest()` 가 부팅 시 호출될 때만 갱신된다.
> 해당 호출이 비활성인 빌드에서는 초기값 0 이 송신되므로 판정에 쓰지 않는다.

### 0x608 배치 변경 (R14 → R15)

| bit | byte | R14 | R15 |
|---|---|---|---|
| 32~39 | 4 | 예약(0) | **`BMS_NvrSRStatus`** |
| 40~47 | 5 | 예약(0) | **`BMS_NvrOk`** |

> 나머지 바이트(0~3, 6~7)는 R14 와 동일하다. **예약 자리를 채우는 변경이므로
> R14 파서는 그대로 동작**하며, FCU DBC 는 신호 2개 추가만 하면 된다.
>
> 📎 전송 규칙·시그널 배치·Value Table·판독 예시는 아래 **「0x608 최종 배치 (R15 기준, 펌웨어 정합)」** 참조.

---

## 📌 R13 → R14 변경사항

| 구분 | ID | 항목 | R13 | R14 |
|---|---|---|---|---|
| 변경 | 0x608 | 카운터 길이 | **16bit×3 + 8bit×2** (bit0/16/32/48/56) | **8bit×4 + 예약16bit + 8bit×2** (bit0/8/16/24 · 예약32~47 · 48/56) |
| 신규 | 0x608 | `BMS_SpiTimeout` | 없음 | **bit24~31 (byte3)** — SPI 대기 타임아웃 누적, 0~200 포화 |
| 변경 | 0x608 | `BMS_Slave1_Err`/`BMS_Slave2_Err` (8bit×2, bit48/56) | 온도 GPIO 경로만 집계 | **`BMS_IsoSpiErr` (16bit, bit48~63)** — `ltc_error_count`, LTC6804 read 전 경로 |
| 구현 | 0x603 | `BSA_Prtct_PackISO_ERR` | bit35 정의만, 펌웨어 세팅 로직 없음(항상 0) | **판정 구현** — `ltc_state==0` 또는 `ltc_error_count>200` 시 세트 |

### 변경 사유

BATIC(LTC6804) isoSPI 통신 장애를 **디버거 연결 없이 CAN 만으로 진단**하기 위한 확장이다.
260910 통신 불능 사례에서, 부팅 중 NVRAM 접근이 타임아웃 없는 SPI 대기 루프에 걸려
`main()` 의 `while(1)` 진입 자체가 실패했고, 이를 외부에서 관측할 수단이 없었다.

- `BMS_SpiTimeout` : SPI 대기 루프 타임아웃 누적. **0 이면 정상.**
- `BSA_Prtct_PackISO_ERR` : isoSPI 통신 실패의 **보호(Fault) 단일 판정 비트.**
- 0x608 프레임 **부재 자체**도 진단 정보 — 부팅 중 정지 시 송신이 끊긴다.

카운터 3종(`BMS_CANRxCount`/`BMS_CT_RxCount`/`BMS_VCU_RxCount`)은 모두 **0~200 범위**로
운용되므로 8bit 로 축소해도 값 손실이 없다. 이로써 확보한 byte3 에 `BMS_SpiTimeout` 을 배치했다.

> ⚠️ **R13 대비 0x608 파싱이 바뀐다.** 상위 장치(FCU) DBC 갱신이 필요하다.

### 0x608 최종 배치 (R15 기준, 펌웨어 정합)

#### (1) 전송 규칙 — CANATX 인자 ↔ 페이로드 바이트

펌웨어는 `CANATX(ID, DLC, D0, D1, D2, D3)` 로 송신하며, **D0~D3 는 각각 16bit 워드**다.
각 워드는 CAN 페이로드에 **LSB first(intel)** 로 실리므로 배치는 아래와 같이 고정된다.

| CANATX 인자 | 펌웨어 변수 | 페이로드 바이트 | 비고 |
|---|---|---|---|
| D0 | `CANARegs.CANTxA` | byte0 = 하위, byte1 = 상위 | bit0~15 |
| D1 | `CANARegs.CANTxB` | byte2 = 하위, byte3 = 상위 | bit16~31 |
| D2 | `CANARegs.CANTxC` | byte4 = 하위, byte5 = 상위 | bit32~47 |
| D3 | `CANARegs.CANTxD` | byte6 = 하위, byte7 = 상위 | bit48~63 |

워드 조립에 쓰는 매크로 정의 (`DSP28x_Project.h:79`):

```c
#define ComBine(Val_H, Val_L)   (((Val_H) << 8) | (Val_L))
```

> ⚠️ **첫 인자가 상위바이트(홀수 byte), 둘째 인자가 하위바이트(짝수 byte)** 다.
> 예: `ComBine(B, A)` → byte(짝) = A, byte(홀) = B.

#### (2) 시그널 배치

| bit | byte | 길이 | 시그널 | 워드 위치 | 펌웨어 소스 | 범위 | 정상값 |
|---|---|---|---|---|---|---|---|
| 0~7 | **0** | 8 | `BMS_CANRxCount` | `CANTxA` 하위 | `CANARegs.MailBoxRxCount & 0x00FF` | 0~200 | 증가 |
| 8~15 | **1** | 8 | `BMS_CT_RxCount` | `CANTxA` 상위 | `CANARegs.MailBox0RxCount & 0x00FF` (전류센서 0x3C5, MBOX0) | 0~200 | 증가 |
| 16~23 | **2** | 8 | `BMS_VCU_RxCount` | `CANTxB` 하위 | `CANARegs.MailBox2RxCount & 0x00FF` (IFCU 0x450) | 0~200 | 증가 |
| 24~31 | **3** | 8 | **`BMS_SpiTimeout`** | `CANTxB` 상위 | `SpiTimeoutCount & 0x00FF` (`F2806x_Spi.c`) **[R14 신규]** | 0~200 포화 | **0** |
| 32~39 | **4** | 8 | **`BMS_NvrSRStatus`** | `CANTxC` 하위 | `NVRAllRegs.SRStatus & 0x00FF` — NVRAM 상태 레지스터 **[R15 신규]** | 0~255 | 0xFF=무응답 |
| 40~47 | **5** | 8 | **`BMS_NvrOk`** | `CANTxC` 상위 | `NVRAllRegs.NvrOk & 0x00FF` — 부팅 왕복 진단 **[R15 신규]** | 0~1 | **1** |
| 48~63 | **6~7** | 16 | **`BMS_IsoSpiErr`** | `CANTxD` 전체 | `ltc_error_count` (`BAT_LTC6802.c`) — LTC6804 read 전 경로 연속 PEC 실패 **[R14 변경]** | 0~65535 | **0** |

#### (3) 펌웨어 구현 (`main.c`, 100ms 주기 case 23)

```c
CANARegs.CANTxA = ComBine((CANARegs.MailBox0RxCount & 0x00FF),(CANARegs.MailBoxRxCount  & 0x00FF));
CANARegs.CANTxB = ComBine((SpiTimeoutCount          & 0x00FF),(CANARegs.MailBox2RxCount & 0x00FF));
CANARegs.CANTxC = ComBine((NVRAllRegs.NvrOk & 0x00FF),(NVRAllRegs.SRStatus & 0x00FF));  /* byte4 SRStatus, byte5 NvrOk */
CANARegs.CANTxD = (unsigned int)ltc_error_count;       /* byte6~7 IsoSpiErr (16bit) */
CANATX(0x608, 8, CANARegs.CANTxA, CANARegs.CANTxB, CANARegs.CANTxC, CANARegs.CANTxD);
```

#### (4) Value Table — NVRAM 진단 (R15 신규)

**`BMS_NvrSRStatus`** (byte4) — MR25H40 상태 레지스터 원본
`bit7=WPEN`, `bit3:2=BP1:BP0`, `bit1=WEL`

| 값 | 약어 | 의미 | 판정 |
|---|---|---|---|
| `0x00` | **MISOLO** | MISO Low 고착 | 배선 이상 (MISO/GPIO55) |
| `0x02` | **NORM** | BP=00, 쓰기보호 해제됨 | **정상** |
| `0x04` | **BP1Q** | BP=01, 상위 1/4 보호 잔존 | 쓰기보호 해제 실패 |
| `0x08` | **BP2Q** | BP=10, 상위 1/2 보호 잔존 | 쓰기보호 해제 실패 |
| `0x0C` | **BPALL** | BP=11, 전 영역 보호 잔존 | 쓰기보호 해제 실패 |
| `0x80` | **WPEN** | 하드웨어 쓰기보호 활성 | `NVR_Lock()` 오호출 의심 |
| `0xFF` | **NORSP** | 칩 무응답 | 미실장·CS(GPIO11)·전원 |

> `BP` 잔존(`0x04`/`0x08`/`0x0C`)은 **칩은 응답하지만 쓰기가 무시되어** SOC 저장만 조용히
> 실패하는 상태다. 펌웨어의 `(sr & 0x0C) != 0` 판정과 대응한다.
>
> ⚠️ `WEL`(bit1)은 쓰기 완료 후 자동 클리어되는 칩이 있어 정상값이 `0x00` 으로 관측될 수 있다.
> 그 경우 `0x00` 을 `NORM` 으로 재정의하고, MISO 고착은 `BMS_NvrOk` 와 조합해 판별한다.

**`BMS_NvrOk`** (byte5) — 부팅 1회 write→read 왕복 진단

| 값 | 약어 | 의미 |
|---|---|---|
| `0x0` | **NOTRUN** | 미실행 — 자체진단이 호출되지 않음 (초기값) |
| `0x1` | **OK** | 왕복 일치 (정상) |
| `0x2` | **NG** | 왕복 불일치 — NVRAM 이상 |

> 초기값(0)과 실패값(2)을 분리해, `NVR_Init()`/`NVRAM_SelfTest()` 가 비활성인 빌드의
> **미실행 상태를 고장으로 오독하지 않도록** 했다. (`NVRAM.c` 실패값 0→2 변경)

**두 값 조합 판정**

| `BMS_NvrOk` | `BMS_NvrSRStatus` | 판정 |
|---|---|---|
| NOTRUN(0) | 0x00 | 자체진단 미실행 — **판정 보류** |
| OK(1) | 0x02 (NORM) | **NVRAM 정상** |
| NG(2) | 0xFF (NORSP) | 칩 무응답 — 미실장·CS·전원 |
| NG(2) | 0x04/0x08/0x0C (BP*) | 응답하나 쓰기보호 잔존 — 쓰기 무시 |
| NG(2) | 0x00 (MISOLO) | MISO 배선 이상 |

#### (5) 판독 예시

수신 페이로드가 `7B 64 32 00 FF 00 00 00` 인 경우:

| byte | 값(hex) | 값(dec) | 해석 |
|---|---|---|---|
| 0 | 7B | 123 | `BMS_CANRxCount` = 123 |
| 1 | 64 | 100 | `BMS_CT_RxCount` = 100 |
| 2 | 32 | 50 | `BMS_VCU_RxCount` = 50 |
| 3 | 00 | 0 | `BMS_SpiTimeout` = 0 → **SPI 정상** |
| 4 | FF | 255 | `BMS_NvrSRStatus` = 0xFF → **NVRAM 무응답** |
| 5 | 00 | 0 | `BMS_NvrOk` = 0 → **자체진단 실패** |
| 6~7 | 00 00 | 0 | `BMS_IsoSpiErr` = 0 → **isoSPI 통신 정상** |

**이상 판정 기준**

| 관측 | 의미 | 조치 |
|---|---|---|
| byte3 > 0 | SPI 대기 타임아웃 발생 (NVRAM 무응답 등) | SPI 버스·NVRAM 점검. BATIC 통신은 유지됨 |
| byte6~7 > 0 | isoSPI read PEC 실패 (연속) | 값이 계속 오르면 LTC6820·isoSPI 배선 점검 |
| byte6~7 > 200 | 연속 실패 200 초과 | 0x603 `BSA_Prtct_PackISO_ERR` 가 함께 세트됨 |
| byte4 = 0xFF | NVRAM 칩 무응답 | NVRAM 전원·CS(GPIO11)·배선 점검. SOC 저장 불가 상태 |
| byte4 = 0x00 | MISO Low 고착 | SPI MISO(GPIO55) 배선 점검 |
| byte4 bit3:2 ≠ 0 | 쓰기보호(BP) 걸림 | `NVR_UnLock()` 동작 확인 |
| byte5 = 0 | 부팅 왕복 진단 실패 | byte3·byte4 와 함께 원인 판별 |
| **0x608 프레임 부재** | 부팅 중 정지 또는 CAN 송신 불가 | 전원·펌웨어 기동 확인 |

---

## 📌 R12 → R13 변경사항

| 구분 | ID | 항목 | R12 | R13 |
|---|---|---|---|---|
| 구조변경 | 0x609 | 셀 전압/온도 | `BSA_CellMux` + A/B/C 슬롯 6신호, **Mux 태그 없음 → 겹침 48건** | **표준 Multiplexed 전개**: `BSA_CellMux`(M) + `BSA_CellVolt00~21`(m0~m7) + `BSA_CellTemp00~21`(m8~m15) |
| 이동 | 0x602 | `BMS_BATIC_Temp` | 0x609/0x60A 소속 | **0x602 bit48** (D3), Signed·0.1℃·−40~120 |
| 변경 | 0x60A | `BMS_Debugging1` | 48bit (bit16~63) | **64bit (bit0~63)** 전체 |
| 오류수정 | 0x608 | StartBit 수식 잔존 | `BMS_CT_RxCount`/`BMS_Slave1_Err`/`BMS_Slave2_Err` StartBit 미계산(수식) | 값 확정 (16 / 48 / 56) |
| 변경 | 0x608 | 카운터 길이 | 8bit×5 (byte0/2/4/6/7, **미사용 24bit**) | **16bit×3 + 8bit×2** (bit0/16/32/48/56), 미사용 비트 **0** |

### 0x609 멀티플렉스 규칙

| Mux 값 | 내용 | 슬롯 배치 | 셀 번호 |
|---|---|---|---|
| 0~7 | 셀 전압 그룹 | A=bit8, B=bit24, C=bit40 | Mux×3 + slot (0~21) |
| 8~15 | 셀 온도 그룹 | A=bit8, B=bit24, C=bit40 | (Mux−8)×3 + slot (0~21) |

> 22셀 구성이므로 Mux7·Mux15의 슬롯C(#23)는 미사용.

### 0x608 최종 배치 (펌웨어 정합)

| bit | 길이 | 시그널 | 펌웨어 |
|---|---|---|---|
| 0~15 | 16 | `BMS_CANRxCount` | `CANTxA = MailBoxRxCount` |
| 16~31 | 16 | `BMS_CT_RxCount` | `CANTxB = MailBox0RxCount` (전류센서 0x3C5, MBOX0) |
| 32~47 | 16 | `BMS_VCU_RxCount` | `CANTxC = MailBox2RxCount` (IFCU 0x450) |
| 48~55 | 8 | `BMS_Slave1_Err` | `CANTxD` 하위바이트 |
| 56~63 | 8 | `BMS_Slave2_Err` | `CANTxD` 상위바이트 |

> 펌웨어는 이미 본 배치와 일치하여 **코드 변경 불필요**. 카운터는 200 초과 시 0 리셋(main.c:1496 등).  
> 다만 주석 문구 정정 권장: `byte2 CT_RxCount` → **byte2~3(16bit)**, `byte4 VCU_RxCount` → **byte4~5(16bit)**.

---

## CAN 통신규약 (NCM)

| ECU | Message | ID | DLC | Cycle[ms] | Signal | Len[bit] | StartBit | ByteOrder | ValueType | Initial | Factor | Offset | Min | Max | Unit | Value Table | Comment | Mux | VCU | BSA | 비고 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| IFCU | IFCU_BSA | 0x450 | 8 | 100 | Ifcu_BSARun | 1 | 8 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=stop;<br>0x1=run; | 0:BSA OFF, 1: BSA On |  | T | R |  |
| IFCU | IFCU_BSA | 0x450 | 8 | 100 | Ifcu_BSAReset | 1 | 9 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=No Action<br>0x1=Reset; | 0:BSA No Action, 1: BSA Fault Reset |  | T | R |  |
| BSA | BSA1 | 0x600 | 8 | 1000 | BSA_Type | 8 | 0 | LSB | Unsigned | 3 | 1 | 0 | 0 | 10 |  | 0x0=D;<br>0x1=P; | 0x0=Development <br>0x1=Production |  | R | T |  |
| BSA | BSA1 | 0x600 | 8 | 1000 | BSA_SW_Ver | 8 | 8 | LSB | Unsigned | 0 | 1 | 0 | 0 | 255 | VER |  | Software Version |  | R | T |  |
| BSA | BSA1 | 0x600 | 8 | 1000 | BSA_Normal_Volt | 16 | 16 | LSB | Unsigned | 80.9 | 0.1 | 0 | 0 | 100 | V |  | 80V Battery pack nominal voltage(공칭전압) |  | R | T |  |
| BSA | BSA1 | 0x600 | 8 | 1000 | BSA_Capacity | 16 | 32 | LSB | Unsigned | 56 | 0.1 | 0 | 30 | 60 | Ah |  | 80V Battery pack battery capacity |  | R | T |  |
| BSA | BSA1 | 0x600 | 8 | 1000 | BSA_Serial | 8 | 48 | LSB | Unsigned | 22 | 1 | 0 | 0 | 200 | S |  | 80V Battery pack CELL configuration |  | R | T |  |
| BSA | BSA1 | 0x600 | 8 | 1000 | BSA_Parallel | 8 | 56 | LSB | Unsigned | 1 | 1 | 0 | 0 | 10 | P |  | 80V Battery pack CELL configuration |  | R | T |  |
| BSA | BSA2 | 0x601 | 8 | 10 | BSA_Volt_Total | 16 | 0 | LSB | Unsigned | 80.9 | 0.1 | 0 | 40 | 120 | V |  | 80V Battery Pack Voltage |  | R | T |  |
| BSA | BSA2 | 0x601 | 8 | 10 | BSA_Curr_Total | 16 | 16 | LSB | Signed | 0 | 0.1 | 0 | -700 | 700 | A |  | 80V Battery Pack Current |  | R | T |  |
| BSA | BSA2 | 0x601 | 8 | 10 | BSA_SOC | 16 | 32 | LSB | Unsigned | 50 | 0.1 | 0 | 0 | 120 | % |  | 80V Battery Pack SOC |  | R | T |  |
| BSA | BSA2 | 0x601 | 8 | 10 | BSA_SOH | 16 | 48 | LSB | Unsigned | 100 | 0.1 | 0 | 0 | 100 | % |  | 80V Battery Pack SOH |  | R | T |  |
| BSA | BSA3 | 0x602 | 8 | 100 | BSA_Ste | 3 | 0 | LSB | Unsigned | 0 | 1 | 0 | 0 | 4 |  | 0x0=Init;<br>0x1=Rdy;<br>0x2=Run;<br>0x3=Wn;<br>0x4=Prt; | BMS State Protection level <br>0 : Init, 1: Ready, 2 : Run, 3 : Warning, 4 : Protection |  | R | T |  |
| BSA | BSA3 | 0x602 | 8 | 100 | BSA_Balance | 1 | 3 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 |  | 0x0=Stop;<br>0x1=Run; | 0 : BalanceOff, 1 : BalanceOn |  | R | T |  |
| BSA | BSA3 | 0x602 | 8 | 100 | BSA_Neg_Rly | 1 | 16 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 |  | 0x0=OP;<br>0x1=CL; | 0 : Open, 1 : Close |  | R | T | 직결 구조로 Neg_Rly는 항상 1(Close) 고정 보고 |
| BSA | BSA3 | 0x602 | 8 | 100 | BSA_Pos_Rly | 1 | 17 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 |  | 0x0=OP;<br>0x1=CL; | 0 : Open, 1 : Close |  | R | T |  |
| BSA | BSA3 | 0x602 | 8 | 100 | BSA_PreChar_Rly | 1 | 18 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 |  | 0x0=OP;<br>0x1=CL; | 0 : Open, 1 : Close |  | R | T |  |
| BSA | BSA3 | 0x602 | 8 | 100 | BSA_Ah | 16 | 32 | LSB | Signed | 0 | 0.1 | 0 | -56 | 56 | Ah |  | BSA의 실시간 Ah 적산값으로, SOC 검증 및 에너지 사용량 확인용 |  | R | T |  |
| BSA | BSA3 | 0x602 | 8 | 100 | BMS_BATIC_Temp | 16 | 48 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | BATIC 측정 배터리팩 내부온도. BSA_Wn_OT/UT, BSA_Prtct_PackTemp_OV/UN 판정에 사용 |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_OC | 1 | 0 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_SOC_OV | 1 | 1 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_SOC_Un | 1 | 2 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_OV | 1 | 3 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_UV | 1 | 4 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_OT | 1 | 5 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_UT | 1 | 6 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_UnbalancePower | 1 | 7 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_Cell_OV | 1 | 8 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_Cell_UV | 1 | 9 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_Cell_UnbalV | 1 | 10 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_Cell_OT | 1 | 11 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_Cell_UT | 1 | 12 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_Cell_UnbalT | 1 | 13 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T |  |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Wn_FCUCAN_ERR | 1 | 14 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Wn; | 0:Normal, 1:Warning |  | R | T | VER15, 적용함 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackOC | 1 | 16 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackOC (CAN16/int0) — 과전류 보호 |  | R | T | 명칭 일치(R9 _OC) |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackSOC_OV | 1 | 17 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackSOC_OV (CAN17/int1) — SOC 과충전 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackSOC_UN | 1 | 18 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackSOC_UN (CAN18/int2) — SOC 과방전 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackVolt_OV | 1 | 19 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackVolt_OV (CAN19/int3) — 팩 과전압 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackVolt_UN | 1 | 20 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackVolt_UN (CAN20/int4) — 팩 저전압 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackTemp_OV | 1 | 21 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackTemp_OV (CAN21/int5) — 팩 과온도 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackTemp_UN | 1 | 22 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackTemp_UN (CAN22/int6) — 팩 저온도 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackUnPWR_BL | 1 | 23 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackUnPWR_BL (CAN23/int7) — 출력 불균형 보호 |  | R | T | 명칭 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_CellVolt_OV | 1 | 24 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.CellVolt_OV (CAN24/int8) — 셀 과전압 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_CellVolt_UN | 1 | 25 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.CellVolt_UN (CAN25/int9) — 셀 저전압 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_CellVolt_BL | 1 | 26 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.CellVolt_BL (CAN26/int10) — 셀 전압편차 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_CellTemp_OV | 1 | 27 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.CellTemp_OV (CAN27/int11) — 셀 과온도 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_CellTemp_UN | 1 | 28 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.CellTemp_UN (CAN28/int12) — 셀 저온도 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_CellTemp_BL | 1 | 29 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.CellTemp_BL (CAN29/int13) — 셀 온도편차 보호 |  | R | T | 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackRLY_ERR | 1 | 30 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackRLY_ERR (CAN30/int14) — 릴레이 에러 보호 |  | R | T | 명칭 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_FAULT15 | 1 | 31 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.FAULT15 (CAN31/int15) — CAN31 예약비트 (보호 판정 제외) |  | R | T | 의도적 불일치(260827 예약비트화, R9 CanTmOut) |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_CellIR_OV | 1 | 32 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.CellIR_OV (CAN32/int16) — 셀 내부저항 과대 보호 |  | R | T | 명칭 일치 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackOcTime_Err | 1 | 33 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackOcTime_Err (CAN33/int17) — 과전류 시간 보호 |  | R | T | 규약 밖 확장 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PrtcOcEvent_Err | 1 | 34 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PrtcOcEvent_Err (CAN34/int18) — 과전류 횟수 보호 |  | R | T | 규약 밖 확장 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackISO_ERR | 1 | 35 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackISO_ERR (CAN35/int19) — ISOSPI 통신 에러. [R16 정정] 판정 **비활성** — 260910(V0.22) 세트 로직 주석 처리, 항상 0(Nor). 통신 안정화 후 원복 예정. 진단은 0x608 BMS_IsoSpiErr 참조 |  | R | T | 규약 밖 확장 · 현재 판정 비활성 |
| BSA | BSA4 | 0x603 | 8 | 100 | BSA_Prtct_PackIMD_ERR | 1 | 36 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | flag | 0x0=Nor;<br>0x1=Prt; | SystemProtect_BIT.PackIMD_ERR (CAN36/int20) — IMD 절연저항 에러 |  | R | T | 규약 밖 확장 |
| BSA | BSA5 | 0x604 | 8 | 100 | BSA_Charge_Cont_PL | 16 | 0 | LSB | Signed | 10 | 0.1 | 0 | 10 | 500 | A |  | 80V BATTERY Pack Charge continuity out Power limit |  | R | T |  |
| BSA | BSA5 | 0x604 | 8 | 100 | BSA_Discharge_Cont_PL | 16 | 16 | LSB | Signed | -10 | 0.1 | 0 | -500 | -10 | A |  | 80V BATTERY Pack Discharge continuity out Power limit |  | R | T |  |
| BSA | BSA5 | 0x604 | 8 | 100 | BSA_Charge_Peak_PL | 16 | 32 | LSB | Signed | 10 | 0.1 | 0 | 10 | 500 | A |  | 80V BATTERY Pack Charge Peak out Power limit |  | R | T |  |
| BSA | BSA5 | 0x604 | 8 | 100 | BSA_Discharge_Peak_PL | 16 | 48 | LSB | Signed | -10 | 0.1 | 0 | -500 | -10 | A |  | 80V BATTERY Pack Discharge Peak out Power limit |  | R | T |  |
| BSA | BSA6 | 0x605 | 8 | 100 | BSA_Cell_MaxV | 16 | 0 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 80V BATTERY Pack 배터리셀_최대전압 |  | R | T |  |
| BSA | BSA6 | 0x605 | 8 | 100 | BSA_Cell_MinV | 16 | 16 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 80V BATTERY Pack 배터리셀_최저전압 |  | R | T |  |
| BSA | BSA6 | 0x605 | 8 | 100 | BSA_Cell_AVGV | 16 | 32 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 80V BATTERY Pack 배터리셀_평균전압 |  | R | T |  |
| BSA | BSA6 | 0x605 | 8 | 100 | BSA_Cell_DeviV | 16 | 48 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1000 | mV |  | 80V BATTERY Pack 배터리셀_전압편차 |  | R | T |  |
| BSA | BSA7 | 0x606 | 8 | 100 | BSA_Cell_MaxT | 16 | 0 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 80V BATTERY Pack 배터리셀_최대온도 |  | R | T |  |
| BSA | BSA7 | 0x606 | 8 | 100 | BSA_Cell_MinT | 16 | 16 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 80V BATTERY Pack 배터리셀_최저온도 |  | R | T |  |
| BSA | BSA7 | 0x606 | 8 | 100 | BSA_Cell_AVGT | 16 | 32 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 80V BATTERY Pack 배터리셀_평균온도 |  | R | T |  |
| BSA | BSA7 | 0x606 | 8 | 100 | BSA_Cell_DeviT | 16 | 48 | LSB | Unsigned | 0 | 0.1 | 0 | 0 | 10 | ℃ |  | 80V BATTERY Pack 배터리셀_온도편차 |  | R | T |  |
| BSA | BSA8 | 0x607 | 8 | 100 | BMS_Cell_MaxIR | 16 | 0 | LSB | Unsigned | 4 | 1 | 0 | 0 | 500 | mΩ |  | Undisclosed |  | R | T |  |
| BSA | BSA8 | 0x607 | 8 | 100 | BMS_Cell_MinIR | 16 | 16 | LSB | Unsigned | 4 | 1 | 0 | 0 | 500 | mΩ |  | Undisclosed |  | R | T |  |
| BSA | BSA8 | 0x607 | 8 | 100 | BMS_Cell_AVGIR | 16 | 32 | LSB | Unsigned | 4 | 1 | 0 | 0 | 500 | mΩ |  | Undisclosed |  | R | T |  |
| BSA | BSA8 | 0x607 | 8 | 100 | BSA_Cell_DeviIR | 16 | 48 | LSB | Unsigned | 4 | 1 | 0 | 0 | 500 | mΩ |  | Undisclosed |  | R | T |  |
| BSA | BSA9 | 0x608 | 8 | 100 | BMS_CANRxCount | 8 | 0 | LSB | Unsigned | 0 | 1 | 0 | 0 | 200 | Cnt |  | byte0 — CANTxA 하위바이트 = MailBoxRxCount & 0x00FF. 전체 CAN Rx 카운터 |  | R | T |  |
| BSA | BSA9 | 0x608 | 8 | 100 | BMS_CT_RxCount | 8 | 8 | LSB | Unsigned | 0 | 1 | 0 | 0 | 200 | Cnt |  | byte1 — CANTxA 상위바이트 = MailBox0RxCount & 0x00FF. 전류센서(0x3C5, MBOX0) Rx 카운터 |  | R | T |  |
| BSA | BSA9 | 0x608 | 8 | 100 | BMS_VCU_RxCount | 8 | 16 | LSB | Unsigned | 0 | 1 | 0 | 0 | 200 | Cnt |  | byte2 — CANTxB 하위바이트 = MailBox2RxCount & 0x00FF. IFCU(0x450) Rx 카운터 |  | R | T |  |
| BSA | BSA9 | 0x608 | 8 | 100 | BMS_SpiTimeout | 8 | 24 | LSB | Unsigned | 0 | 1 | 0 | 0 | 200 | Cnt |  | byte3 — CANTxB 상위바이트 = SpiTimeoutCount & 0x00FF (F2806x_Spi.c). SPI 대기 타임아웃 누적, 0=정상 / 200 포화 [R14 신규] |  | R | T |  |
| BSA | BSA9 | 0x608 | 8 | 100 | BMS_NvrSRStatus | 8 | 32 | LSB | Unsigned | 0 | 1 | 0 | 0 | 255 | - | 0x00=MISOLO;<br>0x02=NORM;<br>0x04=BP1Q;<br>0x08=BP2Q;<br>0x0C=BPALL;<br>0x80=WPEN;<br>0xFF=NORSP; | byte4 — CANTxC 하위바이트 = NVRAllRegs.SRStatus & 0x00FF (NVRAM.h). NVRAM 상태 레지스터 원본, 0xFF=칩 무응답 / 0x00=MISO Low / bit3:2=BP(쓰기보호). NVR_Init() 호출 시에만 갱신 [R15 신규] |  | R | T |  |
| BSA | BSA9 | 0x608 | 8 | 100 | BMS_NvrOk | 8 | 40 | LSB | Unsigned | 0 | 1 | 0 | 0 | 2 | - | 0x0=NOTRUN;<br>0x1=OK;<br>0x2=NG; | byte5 — CANTxC 상위바이트 = NVRAllRegs.NvrOk & 0x00FF. 부팅 1회 write→read 왕복 진단. 0=미실행(초기값) / 1=일치 / 2=불일치. NVRAM_SelfTest() 호출 시에만 갱신 [R15 신규] |  | R | T |  |
| BSA | BSA9 | 0x608 | 8 | 100 | BMS_IsoSpiErr | 16 | 48 | LSB | Unsigned | 0 | 1 | 0 | 0 | 65535 | Cnt |  | byte6~7 — CANTxD 전체 = ltc_error_count (BAT_LTC6802.c). LTC6804 read 전 경로의 연속 PEC 실패, 성공 시 0 리셋. [R16] PackISO_ERR 판정 비활성 상태라 0x603 연동 없음(카운터 자체는 동일) [R14 변경: Slave1/2_Err 8bit×2 → 16bit 통합] |  | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellMux | 8 | 0 | LSB | Unsigned | 0 | 1 | 0 | 0 | 15 | - | 0x0~0x7=Cell Volt Grp;<br>0x8~0xF=Cell Temp Grp; | [Multiplexer] 0~7=셀전압 그룹, 8~15=셀온도 그룹 (그룹당 3셀: A/B/C) | M | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt00 | 16 | 8 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 1 전압 (Mux=0, slot A) | m0 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt01 | 16 | 24 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 2 전압 (Mux=0, slot B) | m0 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt02 | 16 | 40 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 3 전압 (Mux=0, slot C) | m0 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt03 | 16 | 8 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 4 전압 (Mux=1, slot A) | m1 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt04 | 16 | 24 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 5 전압 (Mux=1, slot B) | m1 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt05 | 16 | 40 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 6 전압 (Mux=1, slot C) | m1 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt06 | 16 | 8 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 7 전압 (Mux=2, slot A) | m2 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt07 | 16 | 24 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 8 전압 (Mux=2, slot B) | m2 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt08 | 16 | 40 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 9 전압 (Mux=2, slot C) | m2 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt09 | 16 | 8 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 10 전압 (Mux=3, slot A) | m3 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt10 | 16 | 24 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 11 전압 (Mux=3, slot B) | m3 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt11 | 16 | 40 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 12 전압 (Mux=3, slot C) | m3 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt12 | 16 | 8 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 13 전압 (Mux=4, slot A) | m4 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt13 | 16 | 24 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 14 전압 (Mux=4, slot B) | m4 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt14 | 16 | 40 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 15 전압 (Mux=4, slot C) | m4 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt15 | 16 | 8 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 16 전압 (Mux=5, slot A) | m5 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt16 | 16 | 24 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 17 전압 (Mux=5, slot B) | m5 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt17 | 16 | 40 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 18 전압 (Mux=5, slot C) | m5 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt18 | 16 | 8 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 19 전압 (Mux=6, slot A) | m6 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt19 | 16 | 24 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 20 전압 (Mux=6, slot B) | m6 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt20 | 16 | 40 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 21 전압 (Mux=6, slot C) | m6 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellVolt21 | 16 | 8 | LSB | Unsigned | 3.2 | 0.001 | 0 | 2.8 | 4.5 | V |  | 셀 22 전압 (Mux=7, slot A) | m7 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp00 | 16 | 8 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 1 온도 (Mux=8, slot A) | m8 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp01 | 16 | 24 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 2 온도 (Mux=8, slot B) | m8 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp02 | 16 | 40 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 3 온도 (Mux=8, slot C) | m8 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp03 | 16 | 8 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 4 온도 (Mux=9, slot A) | m9 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp04 | 16 | 24 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 5 온도 (Mux=9, slot B) | m9 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp05 | 16 | 40 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 6 온도 (Mux=9, slot C) | m9 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp06 | 16 | 8 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 7 온도 (Mux=10, slot A) | m10 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp07 | 16 | 24 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 8 온도 (Mux=10, slot B) | m10 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp08 | 16 | 40 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 9 온도 (Mux=10, slot C) | m10 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp09 | 16 | 8 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 10 온도 (Mux=11, slot A) | m11 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp10 | 16 | 24 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 11 온도 (Mux=11, slot B) | m11 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp11 | 16 | 40 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 12 온도 (Mux=11, slot C) | m11 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp12 | 16 | 8 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 13 온도 (Mux=12, slot A) | m12 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp13 | 16 | 24 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 14 온도 (Mux=12, slot B) | m12 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp14 | 16 | 40 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 15 온도 (Mux=12, slot C) | m12 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp15 | 16 | 8 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 16 온도 (Mux=13, slot A) | m13 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp16 | 16 | 24 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 17 온도 (Mux=13, slot B) | m13 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp17 | 16 | 40 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 18 온도 (Mux=13, slot C) | m13 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp18 | 16 | 8 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 19 온도 (Mux=14, slot A) | m14 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp19 | 16 | 24 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 20 온도 (Mux=14, slot B) | m14 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp20 | 16 | 40 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 21 온도 (Mux=14, slot C) | m14 | R | T |  |
| BSA | BSA10 | 0x609 | 8 | 100 | BSA_CellTemp21 | 16 | 8 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | 셀 22 온도 (Mux=15, slot A) | m15 | R | T |  |
| BSA | BSA11 | 0x60A | 8 | 100 | BMS_TimerPrd | 24 | 0 | LSB | Unsigned | 80000 | 1 | 0 | 0 | 100000 | tick |  | byte0~2 — CpuTimer0Regs.PRD.all (Timer0 1ms 주기 카운트, 80MHz 기준 80000=1.000ms). XTAL 정상 시 80000 고정, INTOSC1 폴백 시 80040×(1+449e-6×(T−16.1)) 온도 보정값 [R16 신규, 모니터링 임시 전용] |  | R | T | Debugging1(예약 0) → 모니터링 전용(V0.27/V0.28) |
| BSA | BSA11 | 0x60A | 8 | 100 | BMS_ClkSrcFb | 8 | 24 | LSB | Unsigned | 0 | 1 | 0 | 0 | 1 | - | 0x0=XTAL;<br>0x1=INTOSC1_FB; | byte3 — SysRegs.BAT80VStateReg.bit.ClkSrcFb. 0=외부 크리스털 20MHz 정상, 1=미발진 폴백(INTOSC1, PRD 온도 보정 활성). 0x602 로는 미송신 [R16 신규] |  | R | T | V0.28 |
| BSA | BSA11 | 0x60A | 8 | 100 | BMS_PrdTempLpf | 16 | 32 | LSB | Signed | 16.1 | 0.1 | 0 | -40 | 120 | ℃ |  | byte4~5 — TimerPrdTempLpf×10. PRD 보정용 1차 저역필터 온도(BATIC 다이). 폴백 시에만 갱신, XTAL 정상 시 초기값 16.1℃(161) 고정 [R16 신규] |  | R | T | V0.27 |
| BSA | BSA11 | 0x60A | 8 | 100 | BMS_BATIC_TempRaw | 16 | 48 | LSB | Signed | 25 | 0.1 | 0 | -40 | 120 | ℃ |  | byte6~7 — Bat80VBATICTemperatureF×10. 0x602 BMS_BATIC_Temp 와 동일 소스(필터 전 원시값), 0=읽기 실패 [R16 신규] |  | R | T | V0.27 |

---

## 배터리 제작 규격서 (NCM)

|  |  | 항목 |  |  | 내용 | 비고 |
|---|---|---|---|---|---|---|
|  | 1 | 제품명(과제명) |  |  | 수소지게차 보조배터리 팩 |  |
|  | 2 | 전지<br>구성 | 전지 구성 |  | 22S1P |  |
|  | 3 |  | 전지종류/타입 |  | NCM/파우치 |  |
|  | 4 |  | 동작 전압[V] |  | 66.~90.2V | DoD 80% |
|  | 6 |  | 공칭 전압[V] |  | 80.9 | Cell:3.659(DoD80%) |
|  | 7 |  | 전지 용량[Ah] |  | 56 |  |
|  | 8 |  | 총 에너지 용량[kWh] |  |  | 권장 조건 충방전 시 |
|  | 9 |  | 정격 에너지 용량[kWh,DoD 80%] |  |  | 권장 조건 충방전 시 |
|  | 10 |  | 보관 온도 |  | 0 ~ 35℃ |  |
|  | 11 |  | 충전 | 충전모드 | CV-CC |  |
|  | 12 |  |  | 권장 전류[A] | 18,7A |  |
|  | 13 |  |  | 연속 전류[A] | 56A |  |
|  | 14 |  |  | 최대 전류[A] | 310A (SOC 30~70%), 10sec, 셀 평가 후 제시 |  |
|  | 15 |  |  | 동작 온도(T≥0℃) | 권장 및 연속, 최대 전류 조건 |  |
|  |  |  |  | 동작 온도(T≤0℃) | 충전 전류 디레이팅(Charging Current Derating) |  |
|  | 16 |  | 방전 | 권장 전류 | 56A |  |
|  | 17 |  |  | 연속 전류 | 150A |  |
|  | 18 |  |  | 최대 전류 | 500A(SOC50%↑). 10sec |  |
|  | 19 |  |  | 동작 온도 | .-30 ~ 60℃ |  |
|  | 20 | 외함구조 | 보호 등급 |  | IP54 |  |
|  | 21 |  | 진동 기준 |  | 국토환경부 축전지 48장 충족 |  |
|  | 22 |  | 부식 기준 |  | 고객사 확인 필요 |  |
|  | 23 |  | 냉각 방식 |  | 자연 냉각 방식 |  |
|  | 24 |  | 가스 배출 |  | KC 62619 5.3 참조 |  |
|  | 25 |  | 충돌 기준 |  | KC 62619 7.2.2, KC 62619 7.2.3 충족 |  |
|  | 26 |  | 낙하 기준 |  | KC 62619 7.2.2, KC 62619 7.2.3 충족 |  |
|  | 27 |  | 연소 기준 |  | 국토환경부 축전지 48장 충족 |  |
|  | 28 |  | 열 폭주 기준 |  | 한국선급 배터리 시스템 동일 설계 적용 |  |
|  | 29 |  | 외함 재질 |  | 아연 도금 |  |
|  |  |  | 외함 도색 |  | 흑색 |  |
|  | 30 |  | 외함 치수 |  | 250×490×190 |  |
|  | 31 | 제어 | MCU |  | 32bit Float Microprocessor, 80Mhz |  |
|  | 32 |  | 셀 전압 |  | 측정범위: 0~5V/오차율: ±3mV/해상도/0.001V |  |
|  | 33 |  | 셀 온도 |  | 측정범위: ±150A/오차율: ±0.5%/해상도: 0.1A |  |
|  | 34 |  | 셀 전류 |  | 측정범위: ±150A/오차율: ±0.5%/해상도: 0.1A |  |
|  | 35 |  | 팩 전압 |  | 측정범위: 0 ~ 100V/오차율: ±10mV/해상도: 0.1V |  |
|  | 36 |  | 셀 내부 저항 |  | 측정범위: 0~10mΩ/오차율: T.B.D/해상도: 0.1mΩ |  |
|  | 37 |  | SOC |  | 측정범위: -10~100%/오차율: ±10%/해상도: 0.1% |  |
|  | 38 |  | SOH |  | 측정범위: -10~100%/오차율: ±15%/해상도: 0.1% |  |
|  | 39 |  | 내부  통신 |  | 절연형 SPI |  |
|  | 40 |  | 외부 통신 |  | 절연형 CAN |  |
