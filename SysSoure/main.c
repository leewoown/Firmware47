

/**
 * main.c
 */

#include "DSP28x_Project.h"
#include "parameter.h"
#include "SysVariable.h"
#include "ProtectRelay.h"
#include "BAT_LTC6802.h"
#include "BATAlgorithm.h"
#include "NVRAM.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

/*
 *
 */
void InitGpio(void);

void MemCopy(Uint16 *SourceAddr, Uint16* SourceEndAddr, Uint16* DestAddr);

/*
 *
 */
void InitECanaGpio(void);
void InitECana(void);
void CANATX(unsigned int ID, unsigned char Length, unsigned int Data0, unsigned int Data1,unsigned int Data2,unsigned int Data3);

/*
 *
 */
void SysTimerINIT(SystemReg *s);
void SysVarINIT(SystemReg *s);
void CANRegVarINIT(CANAReg *P);
void DigitalInput(SystemReg *sys);
void DigitalOutput(SystemReg *sys);
/*
 *
 */
void ProtectRelaySateCheck(PrtectRelayReg *p);
void ProtectRelayVarINIT(PrtectRelayReg *p);
void ProtectOffHandle(PrtectRelayReg *p);
void ProtectRelayWakeUpHandle(PrtectRelayReg *p);
void ProtectRelayHandle(PrtectRelayReg *p);
void Bat80V_FanControlHandle(PrtectRelayReg *p);
/*
 *
 */
void Cal80VSysVoltageHandle(SystemReg *s);
void Cal80VSysTemperatureHandle(SystemReg *s);
void Cal80VSysCurrentHandle(SystemReg *s);
/*
 * SOC 알고지름
 */

void CalSocRegsInit(SocReg *P);
void CellP56AhSocInit(SocReg *P);
void CalSocHandle(SocReg *P);
/*
 *
 */
void Cal80VSysFaultCheck(SystemReg *s);
void Cal80VSysAlarmtCheck(SystemReg *s);
void PWRHoldHandle(SystemReg *s);
//void P56PackCurrentLimit(SystemReg *s);   // 260901: 시그니처 변경으로 폐지
void CalP56CurrentLimit(SocReg *p);       // TODO : [검증] 260901_Note1, 0.19 P56 Safety Current Limit 산출(SocReg 입출력)
float32 PackLimitLookupF(const float32 *Table, Uint16 TempIdx, float32 TempRate, Uint16 SocIdx, float32 SocRate);   // TODO : [검증] 260827_Note1, 0.16 전류한계 표 bilinear 보간 헬퍼


void NVRAM_AZoneSaveHandler(NVRZoneAReg *p);
void NVRAM_AZoneReadHandler(NVRZoneAReg *p);
void NVRAM_RecognizeAndInit(NVRZoneAReg *p);
void NVRAM_StateTest(void);
/*
 *
 */
int float32ToInt(float32 Vaule, Uint32 Num);
/*
 *
 */

/*
 *
 */
void SPI_Write(unsigned int WRData);
unsigned int SPI_Read(void);
void BAT_InitSPI(void);
void SPI_BATWrite(unsigned int WRData);
/*
 *
 */
int LTC6804_read_cmd(char address, short command, char data[], int len);
int LTC6804_write_cmd(char address, short command, char data[], int len);
int LTC6804_DieTemperatureRead(int pack_id, float *temperature);
//void TimerPrdTempCompHandle(void);   // TODO : [검증] 261023_Note1, 0.27 Timer0 PRD 온도 보정
void TimerPrdTempCompHandle(SystemReg *s);   // TODO : [검증] 261026_Note1, 0.28 Timer0 PRD 온도 보정 (정의는 DSP28x_Project.c 로 이동, SystemReg 포인터 인자)
void init_PEC15_Table(void);
unsigned short pec15(char *data, int len);
/*--------------------------------------------------------------
 * 260910 : SPI/BATIC 진단값 참조.
 *          SpiTimeoutCount → 0x608 byte3 송신(R14)
 *          ltc_error_count / ltc_state → PackISO_ERR 판정
 *--------------------------------------------------------------*/
extern volatile Uint16 SpiTimeoutCount;    // TODO : [검증] 260910_Note1, 0.21 SPI 대기 타임아웃 누적 (F2806x_Spi.c)
extern int ltc_error_count;                // TODO : [검증] 260910_Note1, 0.21 LTC6804 PEC 에러 누적 (BAT_LTC6802.c)
extern int ltc_state;                      // TODO : [검증] 260910_Note1, 0.21 LTC6804 통신 상태 1=정상 (BAT_LTC6802.c)

int SlaveBMSIint(SlaveReg *s);
int SlaveBmsBalance(SlaveReg *s);
void SlaveVoltagHandler(SlaveReg *s);
void SlaveVoltagBalaHandler(SlaveReg *s);
//int  SlaveBMSDigiteldoutOHandler(SlaveReg *P);
void SlaveBMSDigiteldoutOHandler(SlaveReg *P);
void SalveTempsHandler(SlaveReg *s);


void SalveTempsVoltHandler(SlaveReg *s);
void SalveTempsVoltHandler_B(SlaveReg *s);
void TempTemps(SystemReg *s);
/*
 *  인터럽트 함수 선언
 */
interrupt void cpu_timer0_isr(void);
interrupt void ISR_CANRXINTA(void);
//interrupt void cpu_timer2_isr(void);



SystemReg       SysRegs;

PrtectRelayReg  PrtectRelayRegs;

SlaveReg        Slave1Regs;
SlaveReg        Slave2Regs;
//SlaveReg        Slave3Regs;

NVRAllReg       NVRAllRegs;
/*--------------------------------------------------------------
 * 260910 : NVR_Init() 지연 호출용 1회 실행 플래그.
 *          부팅 시퀀스에서 NVRAM SPI 를 쓰면 BATIC 통신이
 *          죽으므로, INIT 상태 종료 시점으로 미뤄 실행한다.
 *--------------------------------------------------------------*/
Uint16          NvrInitDone = 0U;   // TODO : [검증] 260910_Note1, 0.22 0=미실행 / 1=쓰기보호 해제 완료
NVRZoneAReg     NVRZoneAWRRegs;
NVRZoneAReg     NVRZoneARDRegs;
NVRZoneAReg     NVRZoneAInitRegs;
CANAReg         CANARegs;
SocReg          Farasis56AhSocRegs;

#if DebugBoardMode != 0
DbgReg          DbgRegs;          // TODOS 260726_Note1, 0.14 모사장치 셀전압·온도 CAN 수신 버퍼
#endif



//SocReg          Farasis40AhSocRegs;
//SocReg          Frey60AhSocRegs;

float32         randomCT=0;
float32         randomA=0;
float32         randomC=0;
float32         testct=0;
float32         testctabs=0;
float32         NCMsocTestVoltAGV =3.210;
float32         NUMsocTestVCT =0.0;
float32         LFPsocTestVoltAGV =3.050;
float32         LFPsocTestVCT =0.0;
float32         Slave1Temps=0;
float32         Slave2Temps=0;
float32         Slave3Temps=0;
unsigned int    ProtectRelayCyle=0;
unsigned int    LFPINITFLAG=1;


//extern unsigned int    CellVoltUnBalaneFaulCount=0;
void main(void)
{
//    struct ECAN_REGS ECanaShadow;
    float32 SocSetF;                   // TODO : [검증] 260902_Note1, 0.21 CAN 수동 SOC 설정값[%] 임시
    /*--------------------------------------------------------------
     * 261026 : ramfuncs 복사를 InitSysCtrl() 앞으로 이동. XtalOscSel() 이 부르는
     *          DELAY_US(DSP28x_usDelay) 는 ramfuncs 에 있어, 복사 전에 부르면
     *          빈 RAM 으로 점프해 부팅 실패한다 (260902 R-1 과 동일 원인, SysCtrl.c 59행 TI 주의문).
     *--------------------------------------------------------------*/
    MemCopy(&RamfuncsLoadStart, &RamfuncsLoadEnd, &RamfuncsRunStart);   // TODO : [검증] 261026_Note1, 0.28 XtalOscSel 의 DELAY_US 보다 먼저 복사
    InitSysCtrl();
    /*--------------------------------------------------------------
     * 261026 : XTAL 미발진 폴백. TRM 1.3.2.3.1 — XTAL 선택 중 클럭 상실 시 MCD 가
     *          INTOSC1 로 자동 전환(OSCCLKSRCSEL=0 강제)하고 PLLCR=0 으로 만든다.
     *          InitSysCtrl() 의 InitPll() 이 MCLKSTS 를 지우고 PLLCR=8 을 다시 쓰므로
     *          이 시점은 INTOSC1 x 8 / 2 = 40MHz 상태. MCLKSTS 대신 OSCCLKSRCSEL 로
     *          판정하고 PLLCR=16 으로 재설정해 80MHz 로 복귀한다.
     *--------------------------------------------------------------*/
    SysRegs.BAT80VStateReg.bit.ClkSrcFb = (SysCtrlRegs.CLKCTL.bit.OSCCLKSRCSEL == 0) ? 1 : 0;   // TODO : [검증] 261026_Note1, 0.28 MCD 가 INTOSC1 로 되돌린 경우 = XTAL 미발진
    if(SysRegs.BAT80VStateReg.bit.ClkSrcFb == 1)
    {
        IntOsc1Sel();                              /* turn off dead XTALOSC, keep INTOSC1 */
        InitPll(16, DSP28_DIVSEL);                 /* 10MHz x 16 / 2 = 80MHz */
    }
    /*
     * To check the clock status of the C2000 in operation
     */
  //  GpioCtrlRegs.GPAMUX2.bit.GPIO18 = 3; //enable XCLOCKOUT through GPIO mux
  //  SysCtrlRegs.XCLK.bit.XCLKOUTDIV = 0; //XCLOCKOUT = 1/2* SYSCLK

// Step 2. Initalize GPIO:
// This example function is found in the DSP2803x_Gpio.c file and
// illustrates how to set the GPIO to it's default state.
// For this example use the following configuration:
// Step 3. Clear all interrupts and initialize PIE vector table:
    DINT;
// Initialize PIE control registers to their default state.
// The default state is all PIE interrupts disabled and flags
// are cleared.
// This function is found in the DSP2803x_PieCtrl.c file.
    InitPieCtrl();
// Disable CPU interrupts and clear all CPU interrupt flags:
    IER = 0x0000;
    IFR = 0x0000;
    InitPieVectTable();
    EALLOW;  // This is needed to write to EALLOW protected registers

    /*
     *  인터럽트 함수 선언
     */
    PieVectTable.TINT0 = &cpu_timer0_isr;
    PieVectTable.ECAN0INTA  = &ISR_CANRXINTA;
//    PieVectTable.TINT2 = &cpu_timer2_isr;
    EDIS;    // This is needed to disable write to EALLOW protected registers
    InitGpio();
    /*--------------------------------------------------------------
     * 261026 : XCLKOUT(GPIO18, 모듈 커넥터 PIN39) 분주 설정. XCLK 는 EALLOW 보호
     *          레지스터라 EDIS 뒤의 기존 쓰기는 무시되어 기본값 /4(20MHz)로 동작했다.
     *          클럭 검증용으로 /4 를 명시한다 (XTAL 정상 시 20.000MHz 고정).
     *--------------------------------------------------------------*/
    //GpioCtrlRegs.GPAMUX2.bit.GPIO18 = 3; //enable XCLOCKOUT through GPIO mux
    //SysCtrlRegs.XCLK.bit.XCLKOUTDIV = 2; //XCLOCKOUT = SYSCLK
    EALLOW;
    GpioCtrlRegs.GPAMUX2.bit.GPIO18 = 3;      // TODO : [검증] 261026_Note1, 0.28 GPIO18 = XCLKOUT (InitGpio 와 동일 설정, 명시)
    SysCtrlRegs.XCLK.bit.XCLKOUTDIV = 0;      // TODO : [검증] 261026_Note1, 0.28 XCLKOUT = SYSCLK/4 = 20MHz (0:/4 1:/2 2:/1 3:OFF)
    EDIS;
    InitSpiGpio();
    InitSpi();
    /*--------------------------------------------------------------
     * 260910 : SPI CS 초기 레벨 지정. InitGpio() 는 GPIO10/11 을
     *          출력으로 설정만 하고 값을 주지 않아, 리셋 직후
     *          GPADAT=0 이므로 두 CS 가 Low(활성)로 시작한다.
     *          이 상태에서 NVR_Init()/NVRAM_SelfTest() 가 SPI 를
     *          쓰면 BATIC(LTC6820)도 함께 선택되어 쓰레기 트래픽이
     *          isoSPI 로 나간다. R0 는 NVRAM 전송이 없어 무증상이었다.
     *--------------------------------------------------------------*/
    /*--------------------------------------------------------------
     * 261019 : BATIC CS 초기 레벨 지정 제거 (VER15 동일). NVRAM CS 초기화는 유지
     *--------------------------------------------------------------*/
    //BATDS;                          // TODO : [검증] 260910_Note1, 0.21 BATIC CS High(비활성)로 초기화
    NVR_CE_H;                       // TODO : [검증] 260910_Note1, 0.21 NVRAM CS High(비활성)로 초기화 (parameter.h 의 NvramDS 는 GPB 오기라 사용 불가)

    /*--------------------------------------------------------------
     * 260831 : NVR_Init() 호출 추가(F-1). 쓰기보호(BP) 해제 함수가
     *          정의만 되어 있고 호출처가 없어, 보호가 걸린 칩에서는
     *          WRITE 가 전부 무시되어 LastSOC 가 갱신되지 않았다.
     *          이어서 write→read 왕복 자체 진단을 1회 수행한다(F-3).
     *          결과는 NVRAllRegs.SRStatus / NvrOk 로 확인.
     *--------------------------------------------------------------*/
    /*--------------------------------------------------------------
     * 260902 : R-1 두 호출을 MemCopy/InitFlash 뒤로 이동.
     *          NVR_Init()/NVRAM_SelfTest() 는 내부에서 NVR_SPIWrite/
     *          NVR_SPIRead 를 부르고, 그 안에서 delay_us() 를 쓴다.
     *          delay_us -> DSP28x_usDelay 는 .sect "ramfuncs" 라
     *          Flash 에 저장되고 RAM 에서 실행되는 함수이며, 그 복사를
     *          MemCopy() 가 한다. 복사 전에 부르면 아직 비어 있는 RAM
     *          주소로 점프해 부정기 부팅 실패가 난다.
     *          근거 : SOC_FailR3.md R-1
     *--------------------------------------------------------------*/
    //NVR_Init();                     // TODO : [검증] 260831_Note1, 0.18 F-1 쓰기보호 해제
    //NVRAM_SelfTest();               // TODO : [검증] 260831_Note1, 0.18 F-3 부팅 1회 왕복 진단
    InitECanGpio();
    InitECan();

    //MemCopy(&RamfuncsLoadStart, &RamfuncsLoadEnd, &RamfuncsRunStart);   // TODO : [검증] 261026_Note1, 0.28 InitSysCtrl() 앞으로 이동
    InitFlash();

    /*--------------------------------------------------------------
     * 260910 : BATIC(LTC6804) 통신 불능 추적 경위 — 이 두 호출이 발단.
     *   1) 원인 : 타임아웃 없는 SPI 대기 루프에서 멈춰 main 의
     *             while(1) 진입 자체가 안 됐다(ltc_error_count 0 고정).
     *   2) 대책 : F2806x_Spi.c 대기 루프에 타임아웃(C_SpiWaitTimeout)
     *             + SPI SW reset 복구를 넣어 정지가 아닌 관측 가능한
     *             실패로 바꿨다.
     *   3) 진단 : CAN 0x608(R15) byte4 SRStatus = NORM(0x02) 로
     *             NVRAM 칩 응답·쓰기보호 해제 성공을 확인했다.
     *             무응답(0xFF)이 아니었다. 다만 byte5 NvrOk = NG,
     *             byte6~7 IsoSpiErr = 161 로, SelfTest 의 SPI 전송
     *             (16byte write+read 약 40 회)이 BATIC 통신을
     *             방해함이 드러났다.
     *   4) 결론 : NVR_Init(쓰기보호 해제, 약 3 회 전송)만 유지하고
     *             SelfTest(진단 전용, 기능 무관)는 제거한다.
     *--------------------------------------------------------------*/
    // NVR_Init();                     // TODO : [검증] 260910_Note1, 0.22 F-1 쓰기보호 해제 (SRStatus=NORM 확인됨, 유지)
    /*--------------------------------------------------------------
     * 260910 : SelfTest 만 제거. 16byte write+read 로 SPI 전송이
     *          약 40 회라 BATIC 통신을 방해한다
     *          (CAN 관측 : BMS_IsoSpiErr 161, SpiTimeout 10).
     *          NVR_Init 은 쓰기보호 해제라 기능상 필수이므로 유지하며,
     *          SRStatus=NORM 으로 해제 성공이 이미 확인되었다.
     *          NvrOk 는 미실행(0=NOTRUN)으로 남는다.
     *--------------------------------------------------------------*/
    //NVRAM_SelfTest();               // TODO : [검증] 260910_Note1, 0.22 BATIC 간섭으로 제거 (F-3 진단 전용, 기능 무관)

    ConfigCpuTimer(&CpuTimer0, 80, 1000);
    /*--------------------------------------------------------------
     * 261023 : 주석 90000은 90MHz 시절 잔재(80MHz 기준 80000=1ms). 초기 PRD를 상수로 옮기고
     *          BATIC 온도 연동 보정(TimerPrdTempCompHandle)과 같은 기준값을 쓰도록 한다.
     *--------------------------------------------------------------*/
    //CpuTimer0Regs.PRD.all = 80000;// 90000 is 1msec
    //CpuTimer0Regs.PRD.all = 80400;// 90000 is 1msec
    //CpuTimer0Regs.PRD.all = (Uint32)C_TimerPrdBase;   // TODO : [검증] 261023_Note1, 0.27 80MHz: 80000=1ms, 기준 PRD 80040 (BATIC 16.1℃)
    CpuTimer0Regs.PRD.all = (SysRegs.BAT80VStateReg.bit.ClkSrcFb == 0) ? (Uint32)C_TimerPrdXtal : (Uint32)C_TimerPrdBase;   // TODO : [검증] 261026_Note1, 0.28 XTAL 은 80000 고정, INTOSC1 폴백 시 0.27 기준값
    //   ConfigCpuTimer(&CpuTimer1, 80, 1000000);
    //   ConfigCpuTimer(&CpuTimer2, 80, 1000000);
    CpuTimer0Regs.TCR.all = 0x4001; // Use write-only instruction to set TSS bit = 0
    //  CpuTimer1Regs.TCR.all = 0x4001; // Use write-only instruction to set TSS bit = 0
    //  CpuTimer2Regs.TCR.all = 0x4001; // Use write-only instruction to set TSS bit = 0
//    InitAdc();
//    AdcOffsetSelfCal();
    EALLOW;
    EDIS;    // This is needed to disable write to EALLOW protected registers
    IER |= M_INT1;
    IER |= M_INT13;
    IER |= M_INT14;
    IER |= M_INT9;//test
    PieCtrlRegs.PIEIER1.bit.INTx7 = 1;      // Enable TINT0 in the PIE: Group 1 interrupt 7
    PieCtrlRegs.PIEIER9.bit.INTx5 = 1;      // Enable ECAN-A interrupt of PIE group 9
//  PieCtrlRegs.PIEIER9.bit.INTx1 = 1;      // SCIA RX interrupt of PIE group
    EINT;   // Enable Global interrupt INTM
    ERTM;   // Enable Global realtime interrupt DBGM
    SysRegs.SysMachine =System_STATE_INIT;
    Slave1Regs.StateMachine =STATE_BATIDLE;
    Slave2Regs.StateMachine =STATE_BATIDLE;
//    Slave3Regs.StateMachine =STATE_BATIDLE;
    while(1)
    {

        SysRegs.Maincount++;
        /* 부팅 초기화 완료(INITOK=1) 후에는 VCU 통신 끊김(PackFcu_CANErr) 여부와
         * 무관하게 CAN 송신을 항상 활성 유지 */
        if(SysRegs.BAT80VStateReg.bit.INITOK==1)
        {
            SysRegs.BAT80VStateReg.bit.CANCOMEnable=1;
        }
        switch(SysRegs.SysMachine)
        { 
            case System_STATE_INIT:
                 //SysRegs.BAT80VStateReg.bit.SysSTATE = 0;
                 CANARegs.BAT80VStatus.bit.BATStatus=0;

                 SysTimerINIT(&SysRegs);
                 SysVarINIT(&SysRegs);
                 SysRegs.BAT80VStateReg.bit.ClkSrcFb = (SysCtrlRegs.CLKCTL.bit.OSCCLKSRCSEL == 0) ? 1 : 0;   // TODO : [검증] 261026_Note1, 0.28 SysVarINIT 가 .all=0 으로 지우므로 하드웨어에서 재취득
                 CANRegVarINIT(&CANARegs);
                 CalSocRegsInit(&Farasis56AhSocRegs);
                 ProtectRelayVarINIT(&PrtectRelayRegs);
                 SysRegs.BAT80VDigitalOutPutReg.bit.LEDAlarmOUT=0;
                 SysRegs.BAT80VDigitalOutPutReg.bit.LEDFaultOUT=0;
                 SysRegs.BAT80VDigitalOutPutReg.bit.LEDProtectOUT=0;
                 SysRegs.BAT80VStateReg.bit.CANCOMEnable=0;
                 SysRegs.BAT80VStateReg.bit.BalanceMode=0;
                 SysRegs.BAT80VStateReg.bit.INITOK=0;
                 NVRAllRegs.SEQTimeTick=0;
                 CANARegs.BAT80VFaultCT = 0;
                 SysRegs.Bat80VFaultCurrentF=0.0;
                 SysRegs.Bat80VFaultCurrentF=0.0;

                 /*
                  *
                  */
                 SysRegs.SysRegTimer5msecCount=0;
                 SysRegs.SysRegTimer10msecCount=0;
                 SysRegs.SysRegTimer50msecCount=0;
                 SysRegs.SysRegTimer100msecCount=0;
                 SysRegs.SysRegTimer300msecCount=0;
                 SysRegs.SysRegTimer500msecCount=0;
                 SysRegs.BalanceModeCount=0;
                 SysRegs.BalanceTimeCount=0;
                 SysRegs.Bat80VFaultStatecount=0;
                 CANARegs.MailBoxRxCount =0;
                 CANARegs.MailBox0RxCount =0;
                 CANARegs.MailBox1RxCount =0;
                 CANARegs.MailBox2RxCount =0;
                 /*
                  *
                  */
                 if(Slave1Regs.StateMachine==STATE_BATIDLE)
                 {
                     Slave1Regs.ID=BMS_ID_1;
                     Slave1Regs.ErrorCount=0;
                     SlaveBMSIint(&Slave1Regs);
                     Slave1Regs.Balance.all=0x0000;
                     memset(&Slave1Regs.CellVoltage[0],3250,12);
                     memset(&Slave1Regs.CellTemperature[0],200,12);
                     Slave1Regs.StateMachine = STATE_BATSTANDBY;
                 }
                 if(Slave2Regs.StateMachine==STATE_BATIDLE)
                  {
                      Slave2Regs.ID=BMS_ID_2;
                      Slave2Regs.ErrorCount=0;
                      SlaveBMSIint(&Slave2Regs);
                      Slave2Regs.Balance.all=0x0000;
                      memset(&Slave2Regs.CellVoltage[0],3250,12);
                      memset(&Slave2Regs.CellTemperature[0],200,12);
                      Slave2Regs.StateMachine = STATE_BATSTANDBY;
                 }
                 SysRegs.BAT80VStateReg.bit.CANCOMEnable=0;
                 SysRegs.BAT80VStateReg.bit.BalanceMode=0;
                 SysRegs.BalanceModeCount=0;
                 SysRegs.BalanceTimeCount=0;
                 Farasis56AhSocRegs.state=SOC_STATE_IDLE;
                 SysRegs.BAT80VFaulBuftReg.all=0;
                 
                 /*
                  * CELL VOLTAGE measurement
                  */
#if DebugBoardMode == 0
                 /* TODOS 260726_Note1, 0.14 디버깅모드는 isoSPI 취득 생략 — CAN(0x401~0x406) 수신값 사용 */
                 for(SysRegs.InitValuleCnt=0;SysRegs.InitValuleCnt<5;SysRegs.InitValuleCnt++)
                 {
                     Slave1Regs.StateMachine = STATE_BATREAD;
                     Slave2Regs.StateMachine = STATE_BATREAD;
                     Slave1Regs.ID=BMS_ID_1;

                     SlaveVoltagHandler(&Slave1Regs);
                     Slave2Regs.ID=BMS_ID_2;
                     SlaveVoltagHandler(&Slave2Regs);
                     /*
                      * BAT80V CELL VOLTATGE, SOC
                      * Initialize SOC calculation
                      */
                 }
                 memcpy(&SysRegs.Bat80VCellVoltageF[0],     &Slave1Regs.CellVoltageF[0],sizeof(float32)*11);
                 memcpy(&SysRegs.Bat80VCellVoltageF[11],    &Slave2Regs.CellVoltageF[0],sizeof(float32)*11);
#endif
#if DebugBoardMode != 0
                while(DbgRegs.VoltFlag.all != 0x003F)
                {
                    /* wait for all cell voltage frames (0x401~0x406) */
                }
                DbgRegs.CellVoltF[0]  = (float32)(DbgRegs.CellVolt[0]*0.001);    // TODOS 260726_Note1, 0.14 셀 01 mV to V
                DbgRegs.CellVoltF[1]  = (float32)(DbgRegs.CellVolt[1]*0.001);    // TODOS 260726_Note1, 0.14 셀 02 mV to V
                DbgRegs.CellVoltF[2]  = (float32)(DbgRegs.CellVolt[2]*0.001);    // TODOS 260726_Note1, 0.14 셀 03 mV to V
                DbgRegs.CellVoltF[3]  = (float32)(DbgRegs.CellVolt[3]*0.001);    // TODOS 260726_Note1, 0.14 셀 04 mV to V
                DbgRegs.CellVoltF[4]  = (float32)(DbgRegs.CellVolt[4]*0.001);    // TODOS 260726_Note1, 0.14 셀 05 mV to V
                DbgRegs.CellVoltF[5]  = (float32)(DbgRegs.CellVolt[5]*0.001);    // TODOS 260726_Note1, 0.14 셀 06 mV to V
                DbgRegs.CellVoltF[6]  = (float32)(DbgRegs.CellVolt[6]*0.001);    // TODOS 260726_Note1, 0.14 셀 07 mV to V
                DbgRegs.CellVoltF[7]  = (float32)(DbgRegs.CellVolt[7]*0.001);    // TODOS 260726_Note1, 0.14 셀 08 mV to V
                DbgRegs.CellVoltF[8]  = (float32)(DbgRegs.CellVolt[8]*0.001);    // TODOS 260726_Note1, 0.14 셀 09 mV to V
                DbgRegs.CellVoltF[9]  = (float32)(DbgRegs.CellVolt[9]*0.001);    // TODOS 260726_Note1, 0.14 셀 10 mV to V
                DbgRegs.CellVoltF[10] = (float32)(DbgRegs.CellVolt[10]*0.001);   // TODOS 260726_Note1, 0.14 셀 11 mV to V
                DbgRegs.CellVoltF[11] = (float32)(DbgRegs.CellVolt[11]*0.001);   // TODOS 260726_Note1, 0.14 셀 12 mV to V
                DbgRegs.CellVoltF[12] = (float32)(DbgRegs.CellVolt[12]*0.001);   // TODOS 260726_Note1, 0.14 셀 13 mV to V
                DbgRegs.CellVoltF[13] = (float32)(DbgRegs.CellVolt[13]*0.001);   // TODOS 260726_Note1, 0.14 셀 14 mV to V
                DbgRegs.CellVoltF[14] = (float32)(DbgRegs.CellVolt[14]*0.001);   // TODOS 260726_Note1, 0.14 셀 15 mV to V
                DbgRegs.CellVoltF[15] = (float32)(DbgRegs.CellVolt[15]*0.001);   // TODOS 260726_Note1, 0.14 셀 16 mV to V
                DbgRegs.CellVoltF[16] = (float32)(DbgRegs.CellVolt[16]*0.001);   // TODOS 260726_Note1, 0.14 셀 17 mV to V
                DbgRegs.CellVoltF[17] = (float32)(DbgRegs.CellVolt[17]*0.001);   // TODOS 260726_Note1, 0.14 셀 18 mV to V
                DbgRegs.CellVoltF[18] = (float32)(DbgRegs.CellVolt[18]*0.001);   // TODOS 260726_Note1, 0.14 셀 19 mV to V
                DbgRegs.CellVoltF[19] = (float32)(DbgRegs.CellVolt[19]*0.001);   // TODOS 260726_Note1, 0.14 셀 20 mV to V
                DbgRegs.CellVoltF[20] = (float32)(DbgRegs.CellVolt[20]*0.001);   // TODOS 260726_Note1, 0.14 셀 21 mV to V
                DbgRegs.CellVoltF[21] = (float32)(DbgRegs.CellVolt[21]*0.001);   // TODOS 260726_Note1, 0.14 셀 22 mV to V
                memcpy(&SysRegs.Bat80VCellVoltageF[0],    &DbgRegs.CellVoltF[0],sizeof(float32)*22);
#endif
                 Cal80VSysVoltageHandle(&SysRegs);
                 /*
                  * CELL temperature measurement
                  */
#if DebugBoardMode == 0
                 for(SysRegs.TempInitCount=0;SysRegs.TempInitCount<50;SysRegs.TempInitCount++)
                 {
                     Slave1Regs.ID=BMS_ID_1;
                     Slave1Regs.BATICDO.bit.GPIO1=1;
                     SlaveBMSDigiteldoutOHandler(&Slave1Regs);
                     SalveTempsHandler(&Slave1Regs);                       // TODOS 260726_Note1, 0.14 디버깅모드는 CAN(0x407~0x40C) 수신으로 대체
                    // delay_ms(1);
                     Slave2Regs.ID=BMS_ID_2;
                     Slave2Regs.BATICDO.bit.GPIO1=1;
                     SlaveBMSDigiteldoutOHandler(&Slave2Regs);

                     SalveTempsHandler(&Slave2Regs);                       // TODOS 260726_Note1, 0.14 디버깅모드는 CAN(0x407~0x40C) 수신으로 대체
                   //  delay_ms(1);
                 }
                 memcpy(&SysRegs.Bat80VCellTemperatureF[0],     &Slave1Regs.CellTemperatureF[0],sizeof(float32)*11);
                 memcpy(&SysRegs.Bat80VCellTemperatureF[11],    &Slave2Regs.CellTemperatureF[0],sizeof(float32)*11);
#endif
#if DebugBoardMode != 0
                while(DbgRegs.TempFlag.all != 0x003F)
                {
                    /* wait for all cell temperature frames (0x407~0x40C) */
                }
                DbgRegs.CellTempF[0]=(float32)(DbgRegs.CellTemp[0]*0.1);   // TODOS 260726_Note1, 0.14 셀 01 0.1℃ to ℃
                DbgRegs.CellTempF[1]=(float32)(DbgRegs.CellTemp[1]*0.1);   // TODOS 260726_Note1, 0.14 셀 02 0.1℃ to ℃
                DbgRegs.CellTempF[2]=(float32)(DbgRegs.CellTemp[2]*0.1);   // TODOS 260726_Note1, 0.14 셀 03 0.1℃ to ℃
                DbgRegs.CellTempF[3]=(float32)(DbgRegs.CellTemp[3]*0.1);   // TODOS 260726_Note1, 0.14 셀 04 0.1℃ to ℃
                DbgRegs.CellTempF[4]=(float32)(DbgRegs.CellTemp[4]*0.1);   // TODOS 260726_Note1, 0.14 셀 05 0.1℃ to ℃
                DbgRegs.CellTempF[5]=(float32)(DbgRegs.CellTemp[5]*0.1);   // TODOS 260726_Note1, 0.14 셀 06 0.1℃ to ℃
                DbgRegs.CellTempF[6]=(float32)(DbgRegs.CellTemp[6]*0.1);   // TODOS 260726_Note1, 0.14 셀 07 0.1℃ to ℃
                DbgRegs.CellTempF[7]=(float32)(DbgRegs.CellTemp[7]*0.1);   // TODOS 260726_Note1, 0.14 셀 08 0.1℃ to ℃
                DbgRegs.CellTempF[8]=(float32)(DbgRegs.CellTemp[8]*0.1);   // TODOS 260726_Note1, 0.14 셀 09 0.1℃ to ℃
                DbgRegs.CellTempF[9]=(float32)(DbgRegs.CellTemp[9]*0.1);   // TODOS 260726_Note1, 0.14 셀 10 0.1℃ to ℃
                DbgRegs.CellTempF[10]=(float32)(DbgRegs.CellTemp[10]*0.1); // TODOS 260726_Note1, 0.14 셀 11 0.1℃ to ℃
                DbgRegs.CellTempF[11]=(float32)(DbgRegs.CellTemp[11]*0.1); // TODOS 260726_Note1, 0.14 셀 12 0.1℃ to ℃
                DbgRegs.CellTempF[12]=(float32)(DbgRegs.CellTemp[12]*0.1); // TODOS 260726_Note1, 0.14 셀 13 0.1℃ to ℃
                DbgRegs.CellTempF[13]=(float32)(DbgRegs.CellTemp[13]*0.1); // TODOS 260726_Note1, 0.14 셀 14 0.1℃ to ℃
                DbgRegs.CellTempF[14]=(float32)(DbgRegs.CellTemp[14]*0.1); // TODOS 260726_Note1, 0.14 셀 15 0.1℃ to ℃
                DbgRegs.CellTempF[15]=(float32)(DbgRegs.CellTemp[15]*0.1); // TODOS 260726_Note1, 0.14 셀 16 0.1℃ to ℃
                DbgRegs.CellTempF[16]=(float32)(DbgRegs.CellTemp[16]*0.1); // TODOS 260726_Note1, 0.14 셀 17 0.1℃ to ℃
                DbgRegs.CellTempF[17]=(float32)(DbgRegs.CellTemp[17]*0.1); // TODOS 260726_Note1, 0.14 셀 18 0.1℃ to ℃
                DbgRegs.CellTempF[18]=(float32)(DbgRegs.CellTemp[18]*0.1); // TODOS 260726_Note1, 0.14 셀 19 0.1℃ to ℃
                DbgRegs.CellTempF[19]=(float32)(DbgRegs.CellTemp[19]*0.1); // TODOS 260726_Note1, 0.14 셀 20 0.1℃ to ℃
                DbgRegs.CellTempF[20]=(float32)(DbgRegs.CellTemp[20]*0.1); // TODOS 260726_Note1, 0.14 셀 21 0.1℃ to ℃
                DbgRegs.CellTempF[21]=(float32)(DbgRegs.CellTemp[21]*0.1); // TODOS 260726_Note1, 0.14 셀 22 0.1℃ to ℃
                memcpy(&SysRegs.Bat80VCellTemperatureF[0],     &DbgRegs.CellTempF[0],sizeof(float32)*22);
#endif
                 Cal80VSysTemperatureHandle(&SysRegs);

                 /*
                  *
                  */
                // NVRAM_AZoneReadHandler(&NVRZoneARDRegs);
                 //Farasis56AhSocRegs.NVRSocInitF = (float32)NVRZoneARDRegs.LastSOC/10.0F;

                 /*----------------------------------------
                  * 1. 평균 셀 전압 입력
                  *----------------------------------------*/
                 Farasis56AhSocRegs.CellAgvVoltageF = SysRegs.Bat80VCellAgvVoltageF;
                 /*----------------------------------------
                  * 2. NVR SOC 입력
                  *----------------------------------------*/
                 NVRAM_AZoneReadHandler(&NVRZoneARDRegs);
                 Farasis56AhSocRegs.NVRSocInitF = (float32)NVRZoneARDRegs.LastSOC / 10.0F;
                 /* NVR TODO: 한글 주석 복구 필요(원본 인코딩 손상) */
                //  if(Farasis56AhSocRegs.NVRSocInitF > 100.0F)
                //  {
                //      Farasis56AhSocRegs.NVRSocInitF = 100.0F;
                //  }
                //  else if(Farasis56AhSocRegs.NVRSocInitF < 0.0F)
                //  {
                //      Farasis56AhSocRegs.NVRSocInitF = 0.0F;
                //  }
                /* NVR 유효성 검증 — 비정상이면 무효 마커(-1)로 표시 */
                /*--------------------------------------------------------------
                 * 260910 : LastSOC == 0 을 무효 조건에 추가(< 0 → <= 0).
                 *          NVRAM 쓰기보호(BP)가 풀리지 않아 한 번도 저장되지
                 *          못한 초기 상태(0)가 "SOC 0%" 로 유효 판정되어,
                 *          OCV 계산값(셀 3.55V → 약 17%)을 덮어썼다.
                 *          delta = |17 - 0| = 17 이라 20% 임계 안에 들어
                 *          NVR 이 우선 채택된 것이 원인이다.
                 *          SOC 0% 로 방전된 팩은 셀 저전압 보호에 먼저
                 *          걸리므로, 0 은 정상값이 아니라 미저장으로 본다.
                 *--------------------------------------------------------------*/
                //if((NVRZoneARDRegs.LastSOC < 0) ||                       /* 음수 (0xFFFF=-1 포함) */
                if((NVRZoneARDRegs.LastSOC <= 0) ||                        // TODO : [검증] 260910_Note1, 0.22 0=미저장 → 무효(OCV 강제)
                (NVRZoneARDRegs.LastSOC > 1000) ||                         /* 100% 초과 */
                (NVRZoneARDRegs.MetaVersion == 0xFFFF) ||                  /* 첫 부팅 (Flash 미초기화) */
                (NVRZoneARDRegs.MetaVersion == 0))                         /* MetaVersion 손상 */
                {
                    /* 무효: OCV로 강제 */
                    Farasis56AhSocRegs.NVRSocInitF = -1.0F;                   /* 무효 마커 */
                    
                }
                else
                {
                    Farasis56AhSocRegs.NVRSocInitF = (float32)NVRZoneARDRegs.LastSOC / 10.0F;
                    /* 정상 범위는 NVR 사용 */
                    if(Farasis56AhSocRegs.NVRSocInitF > 100.0F)
                    {
                        Farasis56AhSocRegs.NVRSocInitF = 100.0F;
                    }
                    else if(Farasis56AhSocRegs.NVRSocInitF < 0.0F)
                    {
                        Farasis56AhSocRegs.NVRSocInitF = 0.0F;
                    }
                }
                 /*----------------------------------------
                  * 3. SOC 초기화 (OCV + NVR 판단)
                  *----------------------------------------*/
                 /*--------------------------------------------------------------
                  * 260902 : 부팅 초기화 이중화 정리.
                  *          CellP56AhSocInit() 이 SysSocInitF 판정과 clamp,
                  *          적산 변수 리셋(SysAhF/Old/New, SOCBufF1/2), 최종
                  *          SysSOCF 대입까지 이미 전부 끝낸다. 그런데 아래에서
                  *          같은 판정을 한 번 더 해서 덮어쓰고 있었다.
                  *          F-5 가지가 이쪽에만 있어 두 판정이 이미 어긋나 있었고,
                  *          덮어쓰는 쪽에는 clamp 도 없었다.
                  *          F-5 를 함수 안으로 옮기고(BATAlgorithm.c), 여기서는
                  *          입력만 채운 뒤 함수 결과를 그대로 쓴다.
                  *          아래 4 항 판정 블록과 적산 리셋은 줄 주석으로 보존.
                  *--------------------------------------------------------------*/
                 Farasis56AhSocRegs.NvrCellVoltF = (float32)NVRZoneARDRegs.LastCellV;   // TODO : [검증] 260902_Note1, 0.21 F-5 입력 전달(NVR 저장 셀전압 [mV])

                 CellP56AhSocInit(&Farasis56AhSocRegs);

//                 /*----------------------------------------
//                  * 4. 시스템 SOC 반영
//                  *----------------------------------------*/
//                 Farasis56AhSocRegs.delta = fabs(Farasis56AhSocRegs.SOCbufF - Farasis56AhSocRegs.NVRSocInitF);
//                 /*--------------------------------------------------------------
//                  * 260831 : 휴지 중 전압 변화 판정 추가(F-5).
//                  *          차단 직전 셀전압(LastCellV)과 부팅 시 셀전압이 5mV 이내면
//                  *          그 사이 상태 변화가 없었다고 보고 NVR 값을 그대로 이어받는다.
//                  *          Relaxation 미수렴 전압으로 OCV 재추정하는 것을 막는 것이
//                  *          목적이며, 휴지시간 계측(RTC) 없이 전압만으로 판단한다.
//                  *          LastCellV = 0 은 값이 없는 경우(구버전·무효)라 제외.
//                  *--------------------------------------------------------------*/
//                 Farasis56AhSocRegs.NvrAdopted   = 0u;
//                 Farasis56AhSocRegs.RestVoltDiffF = fabs((Farasis56AhSocRegs.CellAgvVoltageF * 1000.0F)
//                                                        - (float32)NVRZoneARDRegs.LastCellV);   // TODO : [검증] 260831_Note1, 0.18 F-5
//                 /* OCV 값은 SOCbufF 사용 (이미 계산된 값) */
//                 if((Farasis56AhSocRegs.NVRSocInitF >= 0.0F) &&                              /* NVR 유효 */
//                    (NVRZoneARDRegs.LastCellV != 0u) &&                                      /* 저장된 전압 있음 */
//                    (Farasis56AhSocRegs.RestVoltDiffF <= C_SocRestCellVoltDiffmV))           /* 전압 변화 없음 */
//                 {
//                     Farasis56AhSocRegs.SysSocInitF = Farasis56AhSocRegs.NVRSocInitF;        // TODO : [검증] 260831_Note1, 0.18 F-5 NVR 우선
//                     Farasis56AhSocRegs.NvrAdopted  = 1u;
//                 }
//                 else if((Farasis56AhSocRegs.SOCbufF >= C_SocOCVLinearMinF) && (Farasis56AhSocRegs.SOCbufF <= C_SocOCVLinearMaxF))
//                 {
//                    //  /* TODO: 한글 주석 복구 필요(원본 인코딩 손상) */
//                    //  if(Farasis56AhSocRegs.delta > 20.0F)
//                    //  {
//                    //      /* NVR TODO: 한글 주석 복구 필요(원본 인코딩 손상) OCV TODO: 한글 주석 복구 필요(원본 인코딩 손상) */
//                    //      Farasis56AhSocRegs.SysSocInitF = Farasis56AhSocRegs.SOCbufF;
//                    //  }
//                    //  else
//                    //  {
//                    //      /* NVR TODO: 한글 주석 복구 필요(원본 인코딩 손상) NVR TODO: 한글 주석 복구 필요(원본 인코딩 손상) */
//                    //      Farasis56AhSocRegs.SysSocInitF = Farasis56AhSocRegs.NVRSocInitF;
//                    //  }
//                        /* 선형 영역 */
//                    if((Farasis56AhSocRegs.NVRSocInitF < 0.0F) ||              /* NVR 무효 */
//                       (Farasis56AhSocRegs.delta > 20.0F))                     /* NVR과 차이 큼 */
//                    {
//                        Farasis56AhSocRegs.SysSocInitF = Farasis56AhSocRegs.SOCbufF;
//                    }
//                    else
//                    {
//                        Farasis56AhSocRegs.SysSocInitF = Farasis56AhSocRegs.NVRSocInitF;
//                    }
//                 }
//                 else
//                 {
//                    /* 비선형 영역 → NVR 사용, 단 NVR 무효 또는 OCV와 큰 괴리면 OCV 강제 */
//                    // TODO(검증): stale NVR(예: 3.56V인데 NVR=100%) 방지 — delta>20% 시 OCV 폴백 추가
//                    if((Farasis56AhSocRegs.NVRSocInitF < 0.0F) ||              /* NVR 무효 */
//                       (Farasis56AhSocRegs.delta > 20.0F))                     /* NVR과 차이 큼(stale) */
//                    {
//                        /* NVR 무효 or OCV와 큰 괴리: OCV 결과 사용 (clamp된 0 또는 100) */
//                        Farasis56AhSocRegs.SysSocInitF = Farasis56AhSocRegs.SOCbufF;
//                    }
//                    else
//                    {
//                        Farasis56AhSocRegs.SysSocInitF = Farasis56AhSocRegs.NVRSocInitF;
//                    }
//                 }
//                //  else
//                //  {
//                //      /* TODO: 한글 주석 복구 필요(원본 인코딩 손상) NVR TODO: 한글 주석 복구 필요(원본 인코딩 손상) */
//                //      Farasis56AhSocRegs.SysSocInitF = Farasis56AhSocRegs.NVRSocInitF;
//                //  }
//
//                 /*----------------------------------------
//                  * 초기 상태 정렬 (중요)
//                  *----------------------------------------*/
//                 /*--------------------------------------------------------------
//                  * 260831 : F-7(적산분 복원) 미반영 — 현행 0 리셋이 맞다.
//                  *          NVR 의 LastSOC 는 SysSocInitF + 적산분이 이미 더해진
//                  *          최종 SOC(Bat80VSOCF) 라서, 여기서 SysAhF 까지 되살리면
//                  *          SysSOCF = SysSocInitF + SysAhF 계산에서 적산분이
//                  *          두 번 더해진다. LastAh 는 이력 확인용으로만 저장한다.
//                  *--------------------------------------------------------------*/
//                 Farasis56AhSocRegs.SysAhF    = 0.0F;   // TODO : [검증] 260831_Note1, 0.18 F-7 검토 결과 현행 유지
//                 Farasis56AhSocRegs.SysAhOldF = 0.0F;
//                 Farasis56AhSocRegs.SysAhNewF = 0.0F;
//                 /* 최종 SOC */
//                 Farasis56AhSocRegs.SysSOCF = Farasis56AhSocRegs.SysSocInitF;
                 /*----------------------------------------
                  * 5. 상태 전이
                  *----------------------------------------*/
                 CANARegs.BAT80VStatus.bit.BATStatus=0;
                 if(SysRegs.BAT80VStateReg.bit.SysAalarm==1)
                 {
                    CANARegs.BAT80VStatus.bit.BATStatus=3;
                 }
                 if(SysRegs.BAT80VStateReg.bit.SysFault==1)
                 {
                    CANARegs.BAT80VStatus.bit.BATStatus=4;
                 }
                 /*--------------------------------------------------------------
                  * 260910 : NVR_Init() 을 부팅 시퀀스에서 여기로 이동.
                  *          while(1) 진입 전(= LTC6804 초기화 전)에 SPI 를
                  *          쓰면 BATIC 이 비정상 상태가 되어 셀 전압을 전혀
                  *          읽지 못한다(실측 : 셀 전압이 memset 초기값
                  *          3.25V 로 고정, IsoSpiErr 계속 증가).
                  *          런타임 NVRAM 접근(AZoneSave/Read)은 정상이므로,
                  *          INIT 이 끝나 LTC6804 초기화·셀전압 취득이 완료된
                  *          이 시점에 쓰기보호 해제를 1 회만 수행한다.
                  *          ※ NVR_Init() 을 부팅 시퀀스로 되돌리지 말 것.
                  *--------------------------------------------------------------*/
                 if(NvrInitDone == 0U)
                 {
                     NVR_Init();                          // TODO : [검증] 260910_Note1, 0.22 지연 호출 (F-1 쓰기보호 해제, SRStatus 기록)
                     NvrInitDone = 1U;                    // TODO : [검증] 260910_Note1, 0.22 1회만 실행
                 }
                 SysRegs.SysMachine=System_STATE_STANDBY;
            break;
            case System_STATE_STANDBY:
                  /*--------------------------------------------------------------
                   * 260715 : STANDBY는 부팅 초기화 완료 후 대기 상태 → Init(0) 오보고 수정
                   *--------------------------------------------------------------*/
                  //CANARegs.BAT80VStatus.bit.BATStatus=0;
                  CANARegs.BAT80VStatus.bit.BATStatus=1;   // TODO : [검증] 260715_Note1, 0.12 STANDBY 구간 Ready(1) 보고
                  if(SysRegs.BAT80VStateReg.bit.SysAalarm==1)
                  {
                    CANARegs.BAT80VStatus.bit.BATStatus=3;
                  }
                  if(SysRegs.BAT80VStateReg.bit.SysFault==1)
                  {
                    CANARegs.BAT80VStatus.bit.BATStatus=4;
                  }
                  SysRegs.BAT80VStateReg.bit.SysSTATE = 1;
                  SysRegs.BAT80VStateReg.bit.CANCOMEnable=0;
                  SysRegs.BAT80VDigitalOutPutReg.bit.LEDAlarmOUT=0;
                  SysRegs.BAT80VDigitalOutPutReg.bit.LEDFaultOUT=0;
                
                  /*
                   * SChange the state machine to System_STATE_READY
                   */
                  SysRegs.BAT80VFaulBuftReg.all=0;
                  SysRegs.BAT12VFaulBuftReg.all=0;
                  SysRegs.Bat80VFaultStatecount=0;
                  SysRegs.BAT80VFaultReg.bit.CellIR_OV=0;
                  SysRegs.BAT80VFaultReg.bit.PackOcTime_Err =0;
                  SysRegs.BAT80VFaultReg.bit.PrtcOcEvent_Err =0;
                  SysRegs.BAT80VStateReg.bit.CANCOMEnable=1;
                  SysRegs.BAT80VStateReg.bit.INITOK=1;
                  NVRAllRegs.SEQ=NVRAM_AZoneSave;
                  SysRegs.SysMachine=System_STATE_READY;
                  Farasis56AhSocRegs.state= SOC_STATE_RUNNING;
            break;
            case System_STATE_READY:
                 SysRegs.BAT80VStateReg.bit.CANCOMEnable=1;
                 SysRegs.BAT80VStateReg.bit.INITOK=1;
                 SysRegs.BAT80VStateReg.bit.SysSTATE = 1;
                 SysRegs.BAT80VDigitalOutPutReg.bit.LEDAlarmOUT=0;
                 CANARegs.BAT80VStatus.bit.BATStatus=1;
                 if(SysRegs.BAT80VStateReg.bit.SysAalarm==1)
                 {
                    CANARegs.BAT80VStatus.bit.BATStatus=3;
                    SysRegs.BAT80VDigitalOutPutReg.bit.LEDAlarmOUT=1;
                 }
                 else 
                 {
                    SysRegs.BAT80VDigitalOutPutReg.bit.LEDAlarmOUT=0;   
                 }
                 if(SysRegs.BAT80VStateReg.bit.SysFault==1)
                 {
                    CANARegs.BAT80VStatus.bit.BATStatus=4;
                    SysRegs.SysMachine=System_STATE_PROTECTER;
                 }
                 if((CANARegs.PMSCMDRegs.bit.RUNStatus==1)&&(CANARegs.PMSCMDRegs.bit.PrtctReset==1))
                 {
                     PrtectRelayRegs.State.bit.WakeUpEN=0;
                 }
                 if((CANARegs.PMSCMDRegs.bit.RUNStatus==1)&&(CANARegs.PMSCMDRegs.bit.PrtctReset==0))
                 {
                     PrtectRelayRegs.State.bit.WakeUpEN=1;
                     if(SysRegs.BAT80VStateReg.bit.SysFault==1)
                     {
                         SysRegs.SysMachine=System_STATE_PROTECTER;
                         PrtectRelayRegs.State.bit.WakeUpEN=0;
                     }
                     ProtectRelayWakeUpHandle(&PrtectRelayRegs);
                     SysRegs.SysMachine=System_STATE_RUNING;
                 }
            break;
            case System_STATE_RUNING:
                  SysRegs.BAT80VStateReg.bit.CANCOMEnable=1;
                  CANARegs.BAT80VStatus.bit.BATStatus=2;
                  if(SysRegs.BAT80VStateReg.bit.SysAalarm==1)
                  {
                    CANARegs.BAT80VStatus.bit.BATStatus=3;
                    SysRegs.BAT80VDigitalOutPutReg.bit.LEDAlarmOUT=1;
                  }
                  else 
                  {
                    SysRegs.BAT80VDigitalOutPutReg.bit.LEDAlarmOUT=0;   
                  }
                  if(SysRegs.BAT80VStateReg.bit.SysFault==1)
                  {
                    CANARegs.BAT80VStatus.bit.BATStatus=4;
                    SysRegs.SysMachine=System_STATE_PROTECTER;
                  }
                 if(CANARegs.PMSCMDRegs.bit.RUNStatus==0)
                 {
                     PrtectRelayRegs.State.bit.WakeUpEN=0;
                     ProtectRelayWakeUpHandle(&PrtectRelayRegs);
                     SysRegs.SysMachine=System_STATE_READY;
                 }
            break;
            case System_STATE_PROTECTER:
                 CANARegs.BAT80VStatus.bit.BATStatus=4;
                 if(SysRegs.BAT80VStateReg.bit.SysFault==1)
                 {
                     ProtectRelayHandle(&PrtectRelayRegs);
                   // SysRegs.SysMachine=System_STATE_STANDBY;
                 }
                 if(CANARegs.PMSCMDRegs.bit.PrtctReset==1) //TODO : PrtctReset은 Res
                 {
                   //  CANARegs.PMSCMDRegs.bit.PrtctReset=0;
                     SysRegs.BAT80VFaultReg.all=0;
                     SysRegs.BAT80VFaulBuftReg.all=0;
                     SysRegs.BAT80VFaultReg.all=0;
                     SysRegs.BAT80VStateReg.bit.SysFault=0;
                     PrtectRelayRegs.State.all=0;
                     ProtectRelayVarINIT(&PrtectRelayRegs); // TODOS : 26.06.30 Fault 이후에 FCU(VCU)에서 리셋 이후에 릴레이 시퀀스 개선
                     delay_ms(200);
                     SysRegs.SysMachine=System_STATE_INIT;
                 }
                 SysRegs.BAT80VStateReg.bit.CANCOMEnable=1;
                 SysRegs.BAT80VDigitalOutPutReg.bit.LEDAlarmOUT=0;
                 SysRegs.BAT80VDigitalOutPutReg.bit.LEDFaultOUT=1;
            break;
            case System_STATE_NvrInit:
                 SysRegs.BAT80VStateReg.bit.CANCOMEnable=1;
            break;
            case System_STATE_History:

            break;
            case System_STATE_Manual:
            break;

            default :
            break;
        }
        if(SysRegs.CellVoltsampling>=CellVoltsampling100msec)
        {
            /*
             *
             */
            if(SysRegs.Bat80VCurrentAsbF<=6.0)
            {
                SysRegs.BalanceModeCount++;
                if(SysRegs.BalanceModeCount>=100)
                {
                    SysRegs.BalanceModeCount=101;
                    SysRegs.BAT80VStateReg.bit.BalanceMode=1;
                }
            }
            if(SysRegs.Bat80VCurrentAsbF>6.0)
            {
                SysRegs.BAT80VStateReg.bit.BalanceMode=0;
                SysRegs.BAT80VStateReg.bit.BalanceStatStop=0;
                SysRegs.BalanceModeCount=0;
                SysRegs.BalanceTimeCount=0;
            }
            if(SysRegs.Bat80VCellMinVoltageF<3.0)
            {
                SysRegs.BAT80VStateReg.bit.BalanceMode=0;
                SysRegs.BAT80VStateReg.bit.BalanceStatStop=0;
                SysRegs.BalanceModeCount=0;
                SysRegs.BalanceTimeCount=0;
            }
            //SysRegs.BAT80VStateReg.bit.BalanceMode=0;
            if(SysRegs.BAT80VStateReg.bit.BalanceMode==1)
            {
                SysRegs.BalanceTimeCount++;
                if(SysRegs.BalanceTimeCount>10)
                {
                   SysRegs.BAT80VStateReg.bit.BalanceStatStop = !  SysRegs.BAT80VStateReg.bit.BalanceStatStop;
                   SysRegs.BalanceTimeCount=0;
                }
            }
            if(SysRegs.BAT80VStateReg.bit.BalanceStatStop==0)
            {
                /*
                 *
                 */
                Slave1Regs.Balance.all = 0x0000;
                Slave2Regs.Balance.all = 0x0000;
              //Slave3Regs.Balance.all = 0x0000;
                SlaveBmsBalance(&Slave1Regs);
                SlaveBmsBalance(&Slave2Regs);
              //  SlaveBmsBalance(&Slave3Regs);

                Slave1Regs.ID=BMS_ID_1;
#if DebugBoardMode == 0
                SlaveVoltagHandler(&Slave1Regs);                           // TODOS 260726_Note1, 0.14 디버깅모드는 CAN(0x401~0x406) 수신으로 대체
                delay_ms(1);
                Slave2Regs.ID=BMS_ID_2;
                SlaveVoltagHandler(&Slave2Regs);                           // TODOS 260726_Note1, 0.14 디버깅모드는 CAN(0x401~0x406) 수신으로 대체
#endif
                delay_ms(1);
             //   Slave1Regs.BatICTempsF = Slave1Temps;
            //    SalveTempsVoltHandler_B(&Slave1Regs);
                delay_ms(1);
            }
            if(SysRegs.BAT80VStateReg.bit.BalanceStatStop==1)
            {
#if DebugBoardMode == 0
                Slave1Regs.ID=BMS_ID_1;
                Slave1Regs.SysCellMinVoltage = SysRegs.Bat80VCellMinVoltageF;
                SlaveVoltagBalaHandler(&Slave1Regs);
                SlaveBmsBalance(&Slave1Regs);

                Slave2Regs.ID=BMS_ID_2;
                Slave2Regs.SysCellMinVoltage = SysRegs.Bat80VCellMinVoltageF;
                SlaveVoltagBalaHandler(&Slave2Regs);
                SlaveBmsBalance(&Slave2Regs);
#endif  
            }

            SysRegs.CellVoltsampling=0;

        }
        if(SysRegs.CellTempssampling>50)
        {
#if DebugBoardMode == 0
            Slave1Regs.ID=BMS_ID_1;
            Slave1Regs.BATICDO.bit.GPIO1=1;
            SlaveBMSDigiteldoutOHandler(&Slave1Regs);
            delay_ms(5);
            SalveTempsHandler(&Slave1Regs);                                // TODOS 260726_Note1, 0.14 디버깅모드는 CAN(0x407~0x40C) 수신으로 대체
            delay_ms(1);
            Slave2Regs.ID=BMS_ID_2;
            Slave2Regs.BATICDO.bit.GPIO1=1;
            SlaveBMSDigiteldoutOHandler(&Slave2Regs);
            delay_ms(5);
            SalveTempsHandler(&Slave2Regs);                                // TODOS 260726_Note1, 0.14 디버깅모드는 CAN(0x407~0x40C) 수신으로 대체

            delay_ms(1);
            
            Slave1Regs.BatICTempsF = Slave1Temps;   // [주석] 260901_Note1 요청 주석 처리 (구 798행)
            SysRegs.Bat80VBATICTemperatureF = Slave1Regs.BatICTempsF;              // TODO : [검증] 260901_Note1, 0.17 R12 BATIC 내부온도
            CANARegs.BATIC_Temp = (int16)(SysRegs.Bat80VBATICTemperatureF * 10);   // TODO : [검증] 260901_Note1, 0.17 R12 0x609 0.1℃ factor
            LTC6804_DieTemperatureRead(BMS_ID_1, &Slave1Temps);

            SysRegs.CellTempssampling=0;
#endif
        }
        if((NVRAllRegs.SEQTimeTick>100)&&(SysRegs.BAT80VStateReg.bit.INITOK==1))
        {
            NVRZoneAWRRegs.NVramtatusRegs.all=CANARegs.NVRSetRegs.all;
            if(NVRZoneAWRRegs.NVramtatusRegs.bit.NVRManual==1)
            {
                NVRZoneAWRRegs.NVramtatusRegs.bit.NVRSocInit=0;
                NVRZoneAWRRegs.NVramtatusRegs.bit.NVRforceWR=0;
                NVRZoneAWRRegs.NVramtatusRegs.bit.NVRInit=0;
                NVRAllRegs.SEQ=NVRAM_MANUALMode;

            }
            if(NVRZoneAWRRegs.NVramtatusRegs.bit.NVRSocInit==1)
            {
                NVRZoneAWRRegs.NVramtatusRegs.bit.NVRInit=0;
                NVRZoneAWRRegs.NVramtatusRegs.bit.NVRforceWR=0;
                NVRAllRegs.SEQ=NVRAM_NVRSocInit;

            }
            if(NVRZoneAWRRegs.NVramtatusRegs.bit.NVRforceWR==1)
            {
                NVRZoneAWRRegs.NVramtatusRegs.bit.NVRInit=0;
                NVRZoneAWRRegs.NVramtatusRegs.bit.NVRSocInit=0;
                NVRAllRegs.SEQ=NVRAM_NVRforceWR;
            }
            if(NVRZoneAWRRegs.NVramtatusRegs.bit.NVRInit==1)
            {
                NVRZoneAWRRegs.NVramtatusRegs.bit.NVRforceWR=0;
                NVRZoneAWRRegs.NVramtatusRegs.bit.NVRSocInit=0;
                NVRAllRegs.SEQ=NVRAM_NVRInit;
            }
            switch(NVRAllRegs.SEQ)
            {
                case NVRAM_AZoneSave :
                      NVRZoneAWRRegs.MetaVersion=Product_Version;
                      NVRZoneAWRRegs.SysTimeTick++;
                      NVRZoneAWRRegs.LastState = SysRegs.BAT80VStateReg.all;
                      NVRZoneAWRRegs.LastSOC   = (int16)(SysRegs.Bat80VSOCF * 10.0F);
                      /*--------------------------------------------------------------
                       * 260831 : 재기동 판정용 부가 정보 저장(F-5/F-7).
                       *          LastCellV 는 부팅 시 전압 변화 판정에 쓰이고,
                       *          LastAh 는 적산 이력 확인용으로 남긴다.
                       *--------------------------------------------------------------*/
                      NVRZoneAWRRegs.LastCellV = (Uint16)(SysRegs.Bat80VCellAgvVoltageF * 1000.0F);   // TODO : [검증] 260831_Note1, 0.18 F-5
                      NVRZoneAWRRegs.LastAh    = (int16)(Farasis56AhSocRegs.SysAhF * 10.0F);          // TODO : [검증] 260831_Note1, 0.18 F-7 기록용
                      NVRAM_AZoneSaveHandler(&NVRZoneAWRRegs);
                      NVRAllRegs.SEQ=NVRAM_AZoneRead;
                      NVRAllRegs.DebugCount++;
                break;
                case NVRAM_AZoneRead :
                     NVRAM_AZoneReadHandler(&NVRZoneARDRegs);
                     if(NVRAllRegs.DebugCount>200)
                     {
                         NVRAllRegs.DebugCount=0;
                     }
                     NVRAllRegs.SEQ=NVRAM_AZoneSave;
                break;
                case NVRAM_BZoneSave :

                break;
                case NVRAM_CZoneSave :

                break;
                case NVRAM_DZoneSave :

                break;
                case NVRAM_NVRInit :
                     NVRZoneAWRRegs.LastSOC=0;
                     NVRZoneAWRRegs.MetaVersion=0;
                     NVRZoneAWRRegs.LastState=0;
                     NVRZoneAWRRegs.LogHeadIndex=0;
                     NVRZoneAWRRegs.EventHeadIndex=0;
                     NVRZoneAWRRegs.SysTimeTick=0;
                     NVRZoneAWRRegs.LastLogTimestamp=0;
                     NVRZoneAWRRegs.LastEventTimestamp=0;
                   //  NVRAM_AZoneSaveHandler(&NVRZoneAWRRegs);
                    // SysRegs.SysMachine=System_STATE_INIT;
                     NVRAllRegs.SEQ=NVRAM_AZoneRead;
                break;
                case NVRAM_NVRforceWR :

                break;
                case NVRAM_NVRSocInit :
                    /*--------------------------------------------------------------
                     * 260902 : CAN 수동 SOC 설정 결함 4건 수정.
                     *          (1) NVRSocInit 은 0.1% 단위(raw 1000 = 100.0%)인데
                     *              10 으로 나누지 않아 SOC 가 10배로 들어갔다.
                     *          (2) 0~100% 범위 검증이 없었다.
                     *          (3) 트리거와 SEQ 를 지우지 않아 SEQ 가 이 case 에
                     *              머물렀다. 주기 저장(AZoneSave)이 멈추고 매 주기
                     *              SOC 를 다시 강제해 전류 적산분이 반영되지 않았다.
                     *          (4) 적산분(SysAhF)을 0 으로 되돌리지 않아 명령값에
                     *              직전 적산분이 그대로 더해졌다.
                     *--------------------------------------------------------------*/
                    //NVRZoneAWRRegs.LastSOC          = CANARegs.NVRSocInit;
                    //Farasis56AhSocRegs.SysSocInitF  = CANARegs.NVRSocInit;
                    //Farasis56AhSocRegs.CTCount=0;

                    SocSetF = (float32)CANARegs.NVRSocInit / 10.0F;                   // TODO : [검증] 260902_Note1, 0.21 raw 0.1% -> %
                    if(SocSetF > 100.0F)    { SocSetF = 100.0F; }                     // TODO : [검증] 260902_Note1, 0.21 상한 clamp
                    else if(SocSetF < 0.0F) { SocSetF = 0.0F;   }                     // TODO : [검증] 260902_Note1, 0.21 하한 clamp
                    NVRZoneAWRRegs.LastSOC             = (int16)(SocSetF * 10.0F);    // TODO : [검증] 260902_Note1, 0.21 clamp 값으로 저장
                    Farasis56AhSocRegs.SysSocInitF     = SocSetF;                     // TODO : [검증] 260902_Note1, 0.21 기준 SOC 교체
                    Farasis56AhSocRegs.SysAhF          = 0.0F;                        // TODO : [검증] 260902_Note1, 0.21 명령값이 정확히 안착하도록 적산 리셋
                    Farasis56AhSocRegs.SysAhOldF       = 0.0F;                        // TODO : [검증] 260902_Note1, 0.21
                    Farasis56AhSocRegs.SysAhNewF       = 0.0F;                        // TODO : [검증] 260902_Note1, 0.21
                    Farasis56AhSocRegs.SysSOCF         = SocSetF;                     // TODO : [검증] 260902_Note1, 0.21 즉시 반영
                    Farasis56AhSocRegs.CTCount         = 0;
                    CANARegs.NVRSetRegs.bit.NVRSocInit = 0;                           // TODO : [검증] 260902_Note1, 0.21 1회성 트리거 클리어
                    NVRZoneAWRRegs.NVramtatusRegs.bit.NVRSocInit = 0;                 // TODO : [검증] 260902_Note1, 0.21 재진입 방지
                    NVRAllRegs.SEQ                     = NVRAM_AZoneSave;             // TODO : [검증] 260902_Note1, 0.21 주기 저장 복귀
                  //  NVRAM_AZoneSaveHandler(&NVRZoneAWRRegs);
                  //  SysRegs.SysMachine=System_STATE_READY;
                  //  NVRAllRegs.SEQ=NVRAM_AZoneRead;
                break;
                case NVRAM_MANUALMode :

                break;
                default :
                break;
            }
            NVRAllRegs.SEQTimeTick=0;
        }
        if(SysRegs.Maincount>3000){SysRegs.Maincount=0;}


        //LTC6804_DieTemperatureRead(BMS_ID_2, &Slave2Temps);
        //LTC6804_DieTemperatureRead(BMS_ID_3, &Slave3Temps);
        //randValuem =rand();// (float32) rand();
    }

}

/*--------------------------------------------------------------
 * 261026 : TimerPrdTempCompHandle 은 DSP28x_Project.c 로 이동, 전역 TimerPrdTempLpf 는
 *          SystemReg 멤버(SysRegs.TimerPrdTempLpf)로 전환하고 SysVarINIT 에서 초기화.
 * 261023 : INTOSC 온도 드리프트로 1ms 틱(=CAN 송신 주기)이 BATIC 온도와 함께 변동
 *          → BATIC 다이온도 연동으로 Timer0 PRD를 1초마다 보정 (임시 대책, 근본=외부 크리스털)
 *          PRD = 80400 x (1 + k x (T - T_base)), k=C_TimerPrdTempCoef[ppm/℃]
 *--------------------------------------------------------------*/
//float32 TimerPrdTempLpf = C_TimerPrdTempBase;   // TODO : [검증] 261023_Note1, 0.27 PRD 보정용 필터 온도 (0x60A 모니터링)
//void TimerPrdTempCompHandle(void)   // TODO : [검증] 261023_Note1, 0.27 Timer0 PRD 온도 보정
//{
//    //static float32 TempLpf = C_TimerPrdTempBase;   /* filtered BATIC die temp */
//    float32 Temp = SysRegs.Bat80VBATICTemperatureF;
//    float32 PrdNew;
//
//    /* 0.0 means read fail (LTC6804_DieTemperatureRead sets 0 on SPI error) */
//    if((Temp != 0.0) && (Temp > C_TimerPrdTempMin) && (Temp < C_TimerPrdTempMax))
//    {
//        TimerPrdTempLpf += (Temp - TimerPrdTempLpf) * C_TimerPrdLpfGain;   /* 1st-order low-pass */
//        PrdNew = C_TimerPrdBase * (1.0 + C_TimerPrdTempCoef * 1.0e-6 * (TimerPrdTempLpf - C_TimerPrdTempBase));
//    }
//    else
//    {
//        PrdNew = C_TimerPrdBase;   /* temp invalid: keep base PRD */
//    }
//
//    if(fabs(PrdNew - (float32)CpuTimer0Regs.PRD.all) >= C_TimerPrdStep)
//    {
//        CpuTimer0Regs.PRD.all = (Uint32)(PrdNew + 0.5);   /* takes effect at next timer reload */
//    }
//}

interrupt void cpu_timer0_isr(void)
{
   /*--------------------------------------------------------------
    * 261026 : PrtctResetOld 를 ISR 지역 static → SystemReg 멤버(SysRegs.PrtctResetOld)로 이동,
    *          초기화는 SysVarINIT(현재 PrtctReset 값으로 세팅).
    *--------------------------------------------------------------*/
   //static Uint16 PrtctResetOld = 0;   // TODO : [검증] 260722_Note1, 0.13 PrtctReset edge 검출용 이전값
   SysRegs.MainIsr1++;
   NVRAllRegs.SEQTimeTick++;
   SysRegs.SysRegTimer5msecCount++;
   SysRegs.SysRegTimer10msecCount++;
   SysRegs.SysRegTimer50msecCount++;
   SysRegs.SysRegTimer100msecCount++;
   SysRegs.SysRegTimer300msecCount++;
   SysRegs.SysRegTimer500msecCount++;
   SysRegs.SysRegTimer1000msecCount++;
   SysRegs.CellVoltsampling++;
   SysRegs.CellTempssampling++;
   if(SysRegs.SysRegTimer5msecCount   >SysRegTimer5msec)    {SysRegs.SysRegTimer5msecCount=0;}
   if(SysRegs.SysRegTimer10msecCount  >SysRegTimer10msec)   {SysRegs.SysRegTimer10msecCount=0;}
   if(SysRegs.SysRegTimer50msecCount  >SysRegTimer50msec)   {SysRegs.SysRegTimer50msecCount=0;}
   if(SysRegs.SysRegTimer100msecCount >SysRegTimer100msec)  {SysRegs.SysRegTimer100msecCount=0;}
   if(SysRegs.SysRegTimer300msecCount >SysRegTimer300msec)   {SysRegs.SysRegTimer300msecCount=0;}
   if(SysRegs.SysRegTimer1000msecCount>SysRegTimer1000msec)  {SysRegs.SysRegTimer1000msecCount=0;}

   /*
    * DigitalInput detection
    */
   DigitalInput(&SysRegs);
  /*
   * current sensing detection
   */
   //TODO : 전류적산 알고리즘
   if(SysRegs.BAT80VStateReg.bit.INITOK==1)
   {
       Cal80VSysCurrentHandle(&SysRegs);
       Farasis56AhSocRegs.CellAgvVoltageF = SysRegs.Bat80VCellAgvVoltageF;
       Farasis56AhSocRegs.SysSoCCTF       = SysRegs.Bat80VCurrentF;
       Farasis56AhSocRegs.SysSoCCTAbsF    = SysRegs.Bat80VCurrentAsbF;
       /*--------------------------------------------------------------
        * 260831 : 운전 중 OCV 완만 보정(F-6) 진입 조건 입력 전달.
        *--------------------------------------------------------------*/
       Farasis56AhSocRegs.CellTempF       = SysRegs.Bat80VCellAgvTemperatureF;   // TODO : [검증] 260831_Note1, 0.18 F-6
       Farasis56AhSocRegs.CellDivVoltF    = SysRegs.Bat80VCellDivVoltageF;       // TODO : [검증] 260831_Note1, 0.18 F-6
       Farasis56AhSocRegs.SysStateNo      = (Uint16)SysRegs.SysMachine;          // TODO : [검증] 260831_Note1, 0.18 F-6
       CalSocHandle(&Farasis56AhSocRegs);
       SysRegs.Bat80VSOCF = Farasis56AhSocRegs.SysSOCF;
   }

   /*
    * 80V Battery Alarm & Fault Check
    */
   if(SysRegs.BAT80VStateReg.bit.INITOK==1)
   {
       Cal80VSysAlarmtCheck(&SysRegs);
       if(SysRegs.BAT80VAlarmReg.all != 0)
       {
           SysRegs.BAT80VStateReg.bit.SysAalarm=1;
       }
       else
       {
           SysRegs.BAT80VStateReg.bit.SysAalarm=0;
       }
       Cal80VSysFaultCheck(&SysRegs);
       if(SysRegs.BAT80VFaultReg.all != 0)
       {
           SysRegs.BAT80VStateReg.bit.SysFault=1;
       }
   }
   else
   {
       SysRegs.BAT80VStateReg.bit.SysAalarm=0;
       SysRegs.BAT80VStateReg.bit.SysFault=0;
   }
   /*--------------------------------------------------------------
    * 260722 : PrtctReset self-clear(=0)가 READY 가드·WakeUp 가드를 무력화 →
    *          VCU가 PrtctReset을 홀드해도 INIT→RUNNING 반복되어 릴레이 토글.
    *          rising edge(0→1)에서만 리셋 1회 실행, self-clear 제거로 플래그 유지.
    *--------------------------------------------------------------*/
   //if(CANARegs.PMSCMDRegs.bit.PrtctReset==1)
   //{
   //    CANARegs.PMSCMDRegs.bit.PrtctReset=0;
   //    SysRegs.BAT80VFaultReg.all=0;
   //    SysRegs.BAT80VFaulBuftReg.all=0;
   //    SysRegs.BAT80VFaultReg.all=0;
   //    SysRegs.BAT80VStateReg.bit.SysFault=0;
   //    PrtectRelayRegs.State.all=0;          // WakeUpState/WakeUpEN/ProtectRelayCyle 리셋
   //    ProtectRelayVarINIT(&PrtectRelayRegs);
   //    delay_ms(50);
   //    SysRegs.SysMachine=System_STATE_INIT;
   //}
   //if((CANARegs.PMSCMDRegs.bit.PrtctReset==1)&&(PrtctResetOld==0))   // TODO : [검증] 260722_Note1, 0.13 PrtctReset 0→1 edge에서만 리셋(self-clear 제거)
   if((CANARegs.PMSCMDRegs.bit.PrtctReset==1)&&(SysRegs.PrtctResetOld==0))   // TODO : [검증] 261026_Note1, 0.28 이전값을 SysRegs 멤버로 전환 (0.13 에지 판정 로직 동일)
   {
       PrtectRelayRegs.State.bit.WakeUpEN=0;                 // TODO : [검증] 260722_Note1, 0.13 릴레이 ON 중이면 OFF 시퀀스 태우려 WakeUpEN=0
       ProtectRelayWakeUpHandle(&PrtectRelayRegs);           // TODO : [검증] 260722_Note1, 0.13 WakeUpState==1이면 컨택터 물리 OFF(NRlyOff→250ms→PRlyOff)
       SysRegs.BAT80VFaultReg.all=0;
       SysRegs.BAT80VFaulBuftReg.all=0;
       SysRegs.BAT80VFaultReg.all=0;
       SysRegs.BAT80VStateReg.bit.SysFault=0;
       PrtectRelayRegs.State.all=0;          // WakeUpState/WakeUpEN/ProtectRelayCyle 리셋
       ProtectRelayVarINIT(&PrtectRelayRegs);
       delay_ms(50);
       SysRegs.SysMachine=System_STATE_INIT;
   }
   //PrtctResetOld = CANARegs.PMSCMDRegs.bit.PrtctReset;   // TODO : [검증] 260722_Note1, 0.13 edge 검출용 이전값 갱신(매 틱)
   SysRegs.PrtctResetOld = CANARegs.PMSCMDRegs.bit.PrtctReset;   // TODO : [검증] 261026_Note1, 0.28 이전값을 SysRegs 멤버로 전환 (매 틱 갱신 동일)
   switch(SysRegs.SysRegTimer5msecCount)
   {
       case 1:

       break;
       default :
       break;
   }
   switch(SysRegs.SysRegTimer10msecCount)
   {
       case 1:

       break;
       case 2:
               if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
               {
                   CANARegs.BAT80VPT = (unsigned int)(SysRegs.Bat80VVoltageF*10);
                   CANARegs.BAT80VCT = (int)(SysRegs.Bat80VCurrentF*10);
                   CANARegs.BAT80VSOC =(unsigned int)(SysRegs.Bat80VSOCF*10);
                   CANARegs.BAT80VSOH =(unsigned int)(SysRegs.Bat80VSOHF*10);
                   //At 80MHZ, operation time is 0.151msec
                   CANATX(0x601,8,CANARegs.BAT80VPT,CANARegs.BAT80VCT,CANARegs.BAT80VSOC,1000);
               }
       break;
       case 3:
               if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
               {
                
                   /*--------------------------------------------------------------
                    * 260827 : 상위워드 강제 0 제거 — 규약 Protection bit32~39
                    *          (CellIR_OV/PackOcTime_Err/PrtcOcEvent_Err 등)가 항상 0으로
                    *          송신되고, FaultReg 원본까지 100ms마다 지워지던 문제.
                    *          현재 상위비트는 set 로직이 없어 값 변화는 없음(규약 정합만 확보).
                    *--------------------------------------------------------------*/
                   //SysRegs.BAT80VFaultReg.Word.DataH=0X0000; // TODO : [검증] 260808_Note1, 0.15 VER15, VER17 이상 버전, 삭제
                   CANATX(0x603,8,SysRegs.BAT80VAlarmReg.all,SysRegs.BAT80VFaultReg.Word.DataL,SysRegs.BAT80VFaultReg.Word.DataH,0X0000);   // TODO : [검증] 260827_Note1, 0.16 Protection bit16~39 원본 그대로 송신
               }
       break;
       case 5:
               /*  
               if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
               {

                   if(SysRegs.BAT80VStateReg.bit.SysAalarm==1)
                   {
                      SysRegs.BAT80VStateReg.bit.SysSTATE=3;
                   }
                   if(SysRegs.BAT80VStateReg.bit.SysFault==1)
                   {
                      SysRegs.BAT80VStateReg.bit.SysSTATE=4;
                   }
                   CANARegs.BAT80VStatus.bit.BATStatus           = SysRegs.BAT80VStateReg.bit.SysSTATE;
                   CANARegs.BAT80VDigitalOutPutReg.bit.NRlyOUT   = PrtectRelayRegs.State.bit.NRelayDO;
                   CANARegs.BAT80VDigitalOutPutReg.bit.CHARlyOUT = PrtectRelayRegs.State.bit.PreRelayDO;
                   CANARegs.BAT80VDigitalOutPutReg.bit.PRlyOUT   = PrtectRelayRegs.State.bit.PRelayDO;
                   CANARegs.BAT80VStatus.bit.BalanceEN           = SysRegs.BAT80VStateReg.bit.BalanceMode;
                   SysRegs.BAT80VStateReg.bit.SocMode            = Farasis40AhSocRegs.SoCStateRegs.bit.CalMeth;
                   CANARegs.BAT80VAh                             = (int)(Farasis40AhSocRegs.SysAhF*10);
                   CANATX(0x602,8,CANARegs.BAT80VStatus.all,CANARegs.BAT80VDigitalOutPutReg.all,CANARegs.BAT80VAh,SysRegs.BAT80VStateReg.all);
               }
               */
                
                if(SysRegs.BAT80VStateReg.bit.SysAalarm==1)
                {
                    CANARegs.BAT80VStatus.bit.BATStatus=3;
                }
                if(SysRegs.BAT80VStateReg.bit.SysFault==1)
                {
                    CANARegs.BAT80VStatus.bit.BATStatus=4;
                }
               //SysRegs.BAT80VStateReg.bit.SysSTATE           = Slave1Regs.StateMachine;
               CANARegs.BAT80VStatus.bit.BalanceEN           = SysRegs.BAT80VStateReg.bit.BalanceMode;
               //CANARegs.BAT80VDigitalOutPutReg.bit.NRlyOUT   = PrtectRelayRegs.State.bit.NRelayDO;
               CANARegs.BAT80VDigitalOutPutReg.bit.NRlyOUT   = 1;   // TODO : [검증] 260901_Note1, 0.17 R13 Neg_Rly 직결(N릴레이 물리제거) 항상 1(Close) 고정
               CANARegs.BAT80VDigitalOutPutReg.bit.CHARlyOUT = PrtectRelayRegs.State.bit.PreRelayDO;
               CANARegs.BAT80VDigitalOutPutReg.bit.PRlyOUT   = PrtectRelayRegs.State.bit.PRelayDO;
               CANARegs.BAT80VAh                             = (int)(Farasis56AhSocRegs.SysAhF*10);
               SysRegs.BAT80VStateReg.bit.SocMode            = Farasis56AhSocRegs.SoCStateRegs.bit.CalMeth;
               SysRegs.BAT80VStateReg.bit.SysSTATE           = SysRegs.SysMachine;   // TODO : [검증] 260808_Note1, 0.16 상태머신 보고(Init/Ready/Running/Protecter)
               if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
               {
                 /*--------------------------------------------------------------
                  * 260901 : 0x602 D3 R13 반영 — StateReg → BATIC_Temp(bit48, signed 0.1℃)
                  *--------------------------------------------------------------*/
                 //CANATX(0x602,8,CANARegs.BAT80VStatus.all,CANARegs.BAT80VDigitalOutPutReg.all,CANARegs.BAT80VAh,SysRegs.BAT80VStateReg.all);
                 CANATX(0x602,8,CANARegs.BAT80VStatus.all,CANARegs.BAT80VDigitalOutPutReg.all,CANARegs.BAT80VAh,CANARegs.BATIC_Temp);   // TODO : [검증] 260901_Note1, 0.17 R13 0x602 D3=BATIC_Temp
               } 
       default :
       break;
   }
   switch(SysRegs.SysRegTimer50msecCount)
   {
       case 1:
              //LEDSysState_H;
              //At 80MHZ, operation time is 1.29usec
              #if DebugBoardMode == 0
              memcpy(&SysRegs.Bat80VCellVoltageF[0],     &Slave1Regs.CellVoltageF[0],sizeof(float32)*11);
              memcpy(&SysRegs.Bat80VCellVoltageF[11],    &Slave2Regs.CellVoltageF[0],sizeof(float32)*11);
              #endif 
              #if DebugBoardMode != 0

              DbgRegs.CellVoltF[0]  = (float32)(DbgRegs.CellVolt[0]*0.001);    // TODOS 260726_Note1, 0.14 셀 01 mV to V
              DbgRegs.CellVoltF[1]  = (float32)(DbgRegs.CellVolt[1]*0.001);    // TODOS 260726_Note1, 0.14 셀 02 mV to V
              DbgRegs.CellVoltF[2]  = (float32)(DbgRegs.CellVolt[2]*0.001);    // TODOS 260726_Note1, 0.14 셀 03 mV to V
              DbgRegs.CellVoltF[3]  = (float32)(DbgRegs.CellVolt[3]*0.001);    // TODOS 260726_Note1, 0.14 셀 04 mV to V
              DbgRegs.CellVoltF[4]  = (float32)(DbgRegs.CellVolt[4]*0.001);    // TODOS 260726_Note1, 0.14 셀 05 mV to V
              DbgRegs.CellVoltF[5]  = (float32)(DbgRegs.CellVolt[5]*0.001);    // TODOS 260726_Note1, 0.14 셀 06 mV to V
              DbgRegs.CellVoltF[6]  = (float32)(DbgRegs.CellVolt[6]*0.001);    // TODOS 260726_Note1, 0.14 셀 07 mV to V
              DbgRegs.CellVoltF[7]  = (float32)(DbgRegs.CellVolt[7]*0.001);    // TODOS 260726_Note1, 0.14 셀 08 mV to V
              DbgRegs.CellVoltF[8]  = (float32)(DbgRegs.CellVolt[8]*0.001);    // TODOS 260726_Note1, 0.14 셀 09 mV to V
              DbgRegs.CellVoltF[9]  = (float32)(DbgRegs.CellVolt[9]*0.001);    // TODOS 260726_Note1, 0.14 셀 10 mV to V
              DbgRegs.CellVoltF[10] = (float32)(DbgRegs.CellVolt[10]*0.001);   // TODOS 260726_Note1, 0.14 셀 11 mV to V
              DbgRegs.CellVoltF[11] = (float32)(DbgRegs.CellVolt[11]*0.001);   // TODOS 260726_Note1, 0.14 셀 12 mV to V
              DbgRegs.CellVoltF[12] = (float32)(DbgRegs.CellVolt[12]*0.001);   // TODOS 260726_Note1, 0.14 셀 13 mV to V
              DbgRegs.CellVoltF[13] = (float32)(DbgRegs.CellVolt[13]*0.001);   // TODOS 260726_Note1, 0.14 셀 14 mV to V
              DbgRegs.CellVoltF[14] = (float32)(DbgRegs.CellVolt[14]*0.001);   // TODOS 260726_Note1, 0.14 셀 15 mV to V
              DbgRegs.CellVoltF[15] = (float32)(DbgRegs.CellVolt[15]*0.001);   // TODOS 260726_Note1, 0.14 셀 16 mV to V
              DbgRegs.CellVoltF[16] = (float32)(DbgRegs.CellVolt[16]*0.001);   // TODOS 260726_Note1, 0.14 셀 17 mV to V
              DbgRegs.CellVoltF[17] = (float32)(DbgRegs.CellVolt[17]*0.001);   // TODOS 260726_Note1, 0.14 셀 18 mV to V
              DbgRegs.CellVoltF[18] = (float32)(DbgRegs.CellVolt[18]*0.001);   // TODOS 260726_Note1, 0.14 셀 19 mV to V
              DbgRegs.CellVoltF[19] = (float32)(DbgRegs.CellVolt[19]*0.001);   // TODOS 260726_Note1, 0.14 셀 20 mV to V
              DbgRegs.CellVoltF[20] = (float32)(DbgRegs.CellVolt[20]*0.001);   // TODOS 260726_Note1, 0.14 셀 21 mV to V
              DbgRegs.CellVoltF[21] = (float32)(DbgRegs.CellVolt[21]*0.001);   // TODOS 260726_Note1, 0.14 셀 22 mV to V
              memcpy(&SysRegs.Bat80VCellVoltageF[0],    &DbgRegs.CellVoltF[0],sizeof(float32)*22);
              #endif 

              //LEDSysState_L;
       break;
       case 5:

       break;
       case 10:
               //LEDSysState_H;
               //At 80MHZ, operation time is 33usec
               Cal80VSysVoltageHandle(&SysRegs);
               //LEDSysState_L;
       break;
       case 20:
               //LEDSysState_H;
               //At 80MHZ, operation time is 33usec

               //LEDSysState_L;
       break;
       case 30 :
               #if DebugBoardMode == 0
               memcpy(&CANARegs.BAT80VoltageCell[0],     &Slave1Regs.CellVoltage[0],sizeof(Uint16)*11);
               memcpy(&CANARegs.BAT80VoltageCell[11],    &Slave2Regs.CellVoltage[0],sizeof(Uint16)*11);
               #endif 
               #if DebugBoardMode != 0
                memcpy(&CANARegs.BAT80VoltageCell[0],     &DbgRegs.CellVolt[0],sizeof(Uint16)*22);
               #endif

       break;
       case 40 :

       break;
       default :
       break;
   }

   switch(SysRegs.SysRegTimer100msecCount)
   {
       case 5:
                //At 80MHZ, operation time is 0.151msec
                /*--------------------------------------------------------------
                 * 260715 : 통신 복구 시 통신알람 자동 해제(auto-clear) 추가.
                 *          기존은 PackFcu_CANErr이 latch되어 VCU 통신 복구돼도
                 *          재부팅(SysVarINIT) 전까지 알람이 유지되던 문제
                 *--------------------------------------------------------------*/
                SysRegs.SysCanRxCount++;
                if(SysRegs.SysCanRxCount>=10)
                {
                    //CANARegs.PMSCMDRegs.bit.RUNStatus=0;       // TODO : [검증] 260715_Note1, 0.12 PackFcu_CANErr 발생해도 RUN 유지(파워릴레이 유지)
                    /*--------------------------------------------------------------
                     * 260808 : PackFcu_CANErr 검출을 버전별 분기
                     *          VER<16(0.15) → Fault(차단), VER>=16 → Alarm(경고)
                     *--------------------------------------------------------------*/
                /*--------------------------------------------------------------
                 * 260827 : Fault bit15 예약비트(FAULT15)화로 VER 분기 폐지
                 *          통신에러는 Alarm 단일 경로로만 보고 (고객사 요구)
                 *--------------------------------------------------------------*/
                //#if (Product_Version < 16)
                //    SysRegs.BAT80VFaultReg.bit.PackFcu_CANErr=1;   // TODO : [검증] 260808_Note1, 0.15 VER15 통신끊김 Fault(차단)
                //#else
                    SysRegs.BAT80VAlarmReg.bit.PackFcu_CANErr=1;   // TODO : [검증] 260827_Note1, 0.16 통신끊김 Alarm 단일화(Fault 경로 폐지)
                //#endif
                    SysRegs.SysCanRxCount=11000;
                }
                else
                {
                //#if (Product_Version < 16)
                //    SysRegs.BAT80VFaultReg.bit.PackFcu_CANErr=0;
                //#else
                    SysRegs.BAT80VAlarmReg.bit.PackFcu_CANErr=0;   // TODO : [검증] 260827_Note1, 0.16 수신워치독<10(통신정상)이면 통신알람 해제(Fault 분기 폐지)
                //#endif
                }
       break;
       case 8:
                //At 80MHZ, operation time is 0.151msec

       break;
       case 10:
                /*--------------------------------------------------------------
                 * 260827 : 전력한계 고정값 → P56 Safety Current Limit 표 기반
                 *          동적 산출로 변경. 온도/SOC가 느리게 변하므로 100ms
                 *          주기로만 갱신하고, 다음 슬롯(case 11)에서 송신한다.
                 *--------------------------------------------------------------*/
                if(SysRegs.BAT80VStateReg.bit.INITOK==1)
                {
#if FarasisP56Ah
                    /*--------------------------------------------------------------
                     * 260901 : CalP56CurrentLimit 를 SocReg(Farasis56AhSocRegs) 입출력으로 변경.
                     *          입력(온도·SOC·전류)을 SysRegs -> SocRegs 로 복사 후 호출,
                     *          산출된 전류한계를 SocRegs -> SysRegs 로 되복사(하류 송신/판정용).
                     *--------------------------------------------------------------*/
                    //P56PackCurrentLimit(&SysRegs);
                    Farasis56AhSocRegs.Bat80VCellAgvTemperatureF = SysRegs.Bat80VCellAgvTemperatureF;    // TODO : [검증] 260901_Note1, 0.19 P56 입력: 셀 평균 온도
                    Farasis56AhSocRegs.Bat80VSOCF                = SysRegs.Bat80VSOCF;                   // TODO : [검증] 260901_Note1, 0.19 P56 입력: 팩 SOC
                    Farasis56AhSocRegs.Bat80VCurrentF            = SysRegs.Bat80VCurrentF;               // TODO : [검증] 260901_Note1, 0.19 P56 입력: 팩 전류
                    Farasis56AhSocRegs.Bat80VCurrentAsbF         = SysRegs.Bat80VCurrentAsbF;            // TODO : [검증] 260901_Note1, 0.19 P56 입력: 팩 전류 절대값
                    CalP56CurrentLimit(&Farasis56AhSocRegs);                                             // TODO : [검증] 260901_Note1, 0.19 온도·SOC 기반 충/방전 허용전류[A] 갱신 (P56 전용)
                    SysRegs.Bat80VDisCHAPeakFCurrF    = Farasis56AhSocRegs.Bat80VDisCHAPeakFCurrF;       // TODO : [검증] 260901_Note1, 0.19 P56 출력: 5s 방전 한계
                    SysRegs.Bat80VCHAPeakFCurrF       = Farasis56AhSocRegs.Bat80VCHAPeakFCurrF;          // TODO : [검증] 260901_Note1, 0.19 P56 출력: 5s 충전 한계
                    SysRegs.Bat80VDisCHAContintyCurrF = Farasis56AhSocRegs.Bat80VDisCHAContintyCurrF;    // TODO : [검증] 260901_Note1, 0.19 P56 출력: 연속 방전 한계
                    SysRegs.Bat80VCHAContintyCurrF    = Farasis56AhSocRegs.Bat80VCHAContintyCurrF;       // TODO : [검증] 260901_Note1, 0.19 P56 출력: 연속 충전 한계
                    SysRegs.Bat80VUnbalCurrentF       = Farasis56AhSocRegs.Bat80VUnbalCurrentF;          // TODO : [검증] 260901_Note1, 0.19 P56 출력: 연속한계 초과분
#endif
                }
       break;
       case 11:
                //At 80MHZ, operation time is 0.151msec
               if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
               {
                 //SysRegs.Bat80VCHAContintyCurrF    =  12.2;   // TODO : [삭제] 260827_Note1, 0.16 고정값 폐지(P56PackCurrentLimit 산출로 대체)
                 //SysRegs.Bat80VDisCHAContintyCurrF =  8.6;    // TODO : [삭제] 260827_Note1, 0.16 고정값 폐지
                 //SysRegs.Bat80VCHAPeakFCurrF = 20.2;           // TODO : [삭제] 260827_Note1, 0.16 고정값 폐지
                 //SysRegs.Bat80VDisCHAPeakFCurrF = 12.2;        // TODO : [삭제] 260827_Note1, 0.16 고정값 폐지
                 /*--------------------------------------------------------------
                  * 260827 : 전류 극성 규약 반영 — 충전 = 양(+), 방전 = 음(-).
                  *          P56PackCurrentLimit 는 판정 편의상 4종 모두 크기(양수)로
                  *          보관하므로, 송신 시점에만 방전에 -1 을 곱한다.
                  *--------------------------------------------------------------*/
                 //CANARegs.BAT80VDisCHAContintyCurr = (unsigned int)(SysRegs.Bat80VDisCHAContintyCurrF*10);
                 //CANARegs.BAT80VDisCHAPeakCurr     = (unsigned int)(SysRegs.Bat80VDisCHAPeakFCurrF*10);
                 /*--------------------------------------------------------------
                  * 260902 : (형)캐스팅은 소수점 버림이라 보간 잔차가 1LSB(0.1A)
                  *          오차로 드러남 → 충전 +0.5, 방전 -0.5 를 더해 반올림.
                  *--------------------------------------------------------------*/
                 //CANARegs.BAT80VCHAContintyCurr    = (unsigned int)( SysRegs.Bat80VCHAContintyCurrF*10);      // TODO : [검증] 260827_Note1, 0.16 충전 연속한계[0.1A], 양(+)
                 //CANARegs.BAT80VDisCHAContintyCurr = (int)(-1.0F * SysRegs.Bat80VDisCHAContintyCurrF*10);     // TODO : [검증] 260827_Note1, 0.16 방전 연속한계[0.1A], 음(-)으로 반전
                 //CANARegs.BAT80VCHAPeakCurr        = (unsigned int)( SysRegs.Bat80VCHAPeakFCurrF*10);          // TODO : [검증] 260827_Note1, 0.16 충전 피크한계[0.1A], 양(+)
                 //CANARegs.BAT80VDisCHAPeakCurr     = (int)(-1.0F * SysRegs.Bat80VDisCHAPeakFCurrF*10);         // TODO : [검증] 260827_Note1, 0.16 방전 피크한계[0.1A], 음(-)으로 반전
                 CANARegs.BAT80VCHAContintyCurr    = (unsigned int)(( SysRegs.Bat80VCHAContintyCurrF    * 10.0F) + 0.5F);   // TODO : [검증] 260902_Note1, 0.19 충전 연속한계[0.1A] 반올림, 양(+)
                 CANARegs.BAT80VDisCHAContintyCurr = (int)((-1.0F * SysRegs.Bat80VDisCHAContintyCurrF * 10.0F) - 0.5F);     // TODO : [검증] 260902_Note1, 0.19 방전 연속한계[0.1A] 반올림, 음(-)으로 반전
                 CANARegs.BAT80VCHAPeakCurr        = (unsigned int)(( SysRegs.Bat80VCHAPeakFCurrF       * 10.0F) + 0.5F);   // TODO : [검증] 260902_Note1, 0.19 충전 피크한계[0.1A] 반올림, 양(+)
                 CANARegs.BAT80VDisCHAPeakCurr     = (int)((-1.0F * SysRegs.Bat80VDisCHAPeakFCurrF    * 10.0F) - 0.5F);     // TODO : [검증] 260902_Note1, 0.19 방전 피크한계[0.1A] 반올림, 음(-)으로 반전
                 CANATX(0x604,8,CANARegs.BAT80VCHAContintyCurr,CANARegs.BAT80VDisCHAContintyCurr,CANARegs.BAT80VCHAPeakCurr,CANARegs.BAT80VDisCHAPeakCurr);
               }
       break;
       case 14:
           //At 80MHZ, operation time is 0.151msec
                if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
                {
                   CANARegs.BAT80VoltageMax = (unsigned int)(SysRegs.Bat80VCellMaxVoltageF*1000);
                   CANARegs.BAT80VoltageMin = (unsigned int)(SysRegs.Bat80VCellMinVoltageF*1000);
                   CANARegs.BAT80VoltageAgv = (unsigned int)(SysRegs.Bat80VCellAgvVoltageF*1000);
                   CANARegs.BAT80VoltageDiv = (unsigned int)(SysRegs.Bat80VCellDivVoltageF*1000);
                   CANATX(0x605,8,CANARegs.BAT80VoltageMax,CANARegs.BAT80VoltageMin,CANARegs.BAT80VoltageAgv,CANARegs.BAT80VoltageDiv);
                }
       break;
       case 17:
                if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
                {
                    CANARegs.BAT80VTemperaturelMAX    = (int)(SysRegs.Bat80VCellMaxTemperatureF*10);
                    CANARegs.BAT80VTemperaturelMIN    = (int)(SysRegs.Bat80VCellMinTemperatureF*10);
                    CANARegs.BAT80VTemperatureAVG     = (int)(SysRegs.Bat80VCellAgvTemperatureF*10);
                    CANARegs.BAT80VTemperatureDiv     = (int)(SysRegs.Bat80VCellDivTemperatureF*10);
                    CANATX(0x606,8,CANARegs.BAT80VTemperaturelMAX,CANARegs.BAT80VTemperaturelMIN,CANARegs.BAT80VTemperatureAVG,CANARegs.BAT80VTemperatureDiv);
                }
       break;
       case 20:
                if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
                {
                   CANARegs.BAT80VBatIRlMAX=50;
                   CANARegs.BAT80VBatIRlMIN=40;
                   CANARegs.BAT80VBatIRAVG=45;
                   CANARegs.BAT80VBatIRDiv=CANARegs.BAT80VBatIRlMAX-CANARegs.BAT80VBatIRlMIN;
                   CANATX(0x607,8,CANARegs.BAT80VBatIRlMAX,CANARegs.BAT80VBatIRlMIN,CANARegs.BAT80VBatIRAVG,CANARegs.BAT80VBatIRDiv);
                }
       break;
       case 23:
                /*--------------------------------------------------------------
                 * 260910 : PackISO_ERR(isoSPI 통신 에러) 판정 신설.
                 *          비트 정의만 있고 세팅 로직이 없어 항상 0이었다.
                 *          ltc_error_count 는 LTC6804_read_cmd 에서 PEC 일치 시
                 *          0 으로 리셋되므로 연속 실패 횟수를 뜻한다.
                 *          CAN 송신 여부와 무관하게 판정해야 하므로
                 *          CANCOMEnable 조건 밖에 둔다.
                 *--------------------------------------------------------------*/
                /*--------------------------------------------------------------
                 * 260910 : ltc_state 단독 조건 제거.
                 *          ltc_state 는 직전 read 1회 결과라, PEC 가 한 번만
                 *          어긋나도 즉시 폴트가 서고 다음 성공에 풀려
                 *          플래그가 깜빡였다(CAN 관측 : PackISO_ERR 간헐 펄스).
                 *          그 탓에 임계값 C_IsoSpiErrLimit(200) 이 한 번도
                 *          쓰이지 않았다. 연속 실패 카운터만으로 판정한다.
                 *--------------------------------------------------------------*/
                /*--------------------------------------------------------------
                 * 260910 : PackISO_ERR 판정 일시 비활성.
                 *          BATIC 통신 원인 규명 중 폴트가 서면 보호 동작이
                 *          끼어들어 절연시험을 방해한다. 비트 정의
                 *          (DSP28x_Project.h bit19 → CAN35)는 그대로 두고
                 *          세트 로직만 막는다. 세트하는 곳이 없으므로
                 *          값은 0(Nor)로 유지된다.
                 *          통신 안정화 후 원복할 것.
                 *          진단은 0x608 byte6~7 IsoSpiErr 로 계속 가능하다.
                 *--------------------------------------------------------------*/
                //if((ltc_state == 0) || (ltc_error_count > C_IsoSpiErrLimit))
                //if(ltc_error_count > C_IsoSpiErrLimit)
                //{
                //    SysRegs.BAT80VFaultReg.bit.PackISO_ERR = 1;   // TODO : [검증] 260910_Note1, 0.22 isoSPI 연속 실패 200회 초과 시 Fault
                //}
                //else
                //{
                //    SysRegs.BAT80VFaultReg.bit.PackISO_ERR = 0;   // TODO : [검증] 260910_Note1, 0.22 통신 정상이면 해제
                //}
                //[비활성] 260910_Note1, 0.22 PackISO_ERR 판정 일시 제거 — 통신 규명 후 원복

                if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
                {
                    /*--------------------------------------------------------------
                     * 260910 : 0 리셋 → 200 포화로 변경.
                     *          리셋 방식이면 통신 두절 시 0x608 의
                     *          Slave1/2_Err 가 0~200 을 순환해 정상(0)과
                     *          구분되지 않는 구간이 생긴다.
                     *          ErrorCountA/B 는 이미 포화 방식이다.
                     *          규약 0x608 Max 가 200 이므로 상한은 200 유지.
                     *--------------------------------------------------------------*/
                    //if(Slave1Regs.ErrorCount>200)
                    //{
                    //    Slave1Regs.ErrorCount=0;
                    //}
                    //if(Slave2Regs.ErrorCount>200)
                    //{
                    //    Slave2Regs.ErrorCount=0;
                    //}
                    if(Slave1Regs.ErrorCount>200)
                    {
                        Slave1Regs.ErrorCount=200;   // TODO : [검증] 260910_Note1, 0.21 리셋→200 포화 (진단값 순환 방지)
                    }
                    if(Slave2Regs.ErrorCount>200)
                    {
                        Slave2Regs.ErrorCount=200;   // TODO : [검증] 260910_Note1, 0.21 리셋→200 포화 (진단값 순환 방지)
                    }
                    /*--------------------------------------------------------------
                     * 260910 : 0x608 배치 R14 정합 — 8bit×4 + 예약16bit + 16bit
                     *   byte0 CANRxCount / byte1 CT_RxCount / byte2 VCU_RxCount /
                     *   byte3 SpiTimeout / byte4~5 예약(0) /
                     *   byte6~7 IsoSpiErr(= ltc_error_count, 16bit)
                     *   카운터 3종을 16bit→8bit 로 줄여 SpiTimeout 자리를 확보.
                     *   모든 카운터는 0~200 범위라 8bit 로 손실 없음(0xFF 마스크).
                     *
                     *   byte6~7 : Slave1/2_Err(8bit×2) → ltc_error_count 로 교체.
                     *   Slave1/2Regs.ErrorCount 는 SalveTempsVoltHandler(온도 GPIO)
                     *   경로만 세어 셀전압 읽기 실패가 보이지 않았다.
                     *   ltc_error_count 는 LTC6804_read_cmd 모든 경로에서 갱신되어
                     *   통신 실패를 대표하며, PackISO_ERR 판정과 동일한 소스다.
                     *   포화가 없어 8bit wrap 을 피하려 16bit 로 싣는다.
                     *--------------------------------------------------------------*/
                    //CANARegs.CANTxA = CANARegs.MailBoxRxCount;                                // TODO : [검증] 260901_Note1, 0.17 R13 byte0~1(16bit) CANRxCount(전체 CAN Rx)
                    //CANARegs.CANTxB = CANARegs.MailBox0RxCount;                               // TODO : [검증] 260901_Note1, 0.17 R13 byte2~3(16bit) CT_RxCount(전류센서 0x3C5)
                    //CANARegs.CANTxC = CANARegs.MailBox2RxCount;                               // TODO : [검증] 260901_Note1, 0.17 R13 byte4~5(16bit) VCU_RxCount(IFCU 0x450, 0~200)
                    CANARegs.CANTxA = ComBine((CANARegs.MailBox0RxCount & 0x00FF),(CANARegs.MailBoxRxCount  & 0x00FF));   // TODO : [검증] 260910_Note1, 0.21 R14 byte0 CANRxCount, byte1 CT_RxCount
                    CANARegs.CANTxB = ComBine((SpiTimeoutCount          & 0x00FF),(CANARegs.MailBox2RxCount & 0x00FF));   // TODO : [검증] 260910_Note1, 0.21 R14 byte2 VCU_RxCount, byte3 SpiTimeout(신규)
                    //CANARegs.CANTxC = 0x0000;                                               // TODO : [검증] 260910_Note1, 0.21 R14 byte4~5 예약(0)
                    CANARegs.CANTxC = ComBine((NVRAllRegs.NvrOk & 0x00FF),(NVRAllRegs.SRStatus & 0x00FF));   // TODO : [검증] 260910_Note1, 0.22 R15 byte4 NvrSRStatus(0xFF=무응답), byte5 NvrOk(0=미실행/1=정상/2=실패)
                    //CANARegs.CANTxD = ComBine(Slave2Regs.ErrorCount,Slave1Regs.ErrorCount);   // TODO : [검증] 260809_Note1, 0.16 byte6 Slave1_Err, byte7 Slave2_Err
                    CANARegs.CANTxD = (unsigned int)ltc_error_count;                          // TODO : [검증] 260910_Note1, 0.22 byte6~7 IsoSpiErr(연속 PEC 실패, 0 정상)
                    CANATX(0x608,8,CANARegs.CANTxA,CANARegs.CANTxB,CANARegs.CANTxC, CANARegs.CANTxD);
                    /*--------------------------------------------------------------
                     * 260808 : AlarmNum 미사용(write-only) 제거 예정
                     *--------------------------------------------------------------*/
                    //CANARegs.AlarmNum +=1;              // TODO : [삭제] 260808_Note1, 0.15 미참조 dead
                    //if(CANARegs.AlarmNum>=13)
                    //{
                    //    CANARegs.AlarmNum =0;
                    //}
                }
       break;
       case 26:

       break;
       case 30:
               if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
               {
                   /*--------------------------------------------------------------
                    * 260901 : 0x609 R12 반영 — 셀전압 순환 → BMS_BATIC_Temp(팩 내부온도)
                    *          D0=BATIC_Temp(0.1℃, signed), D1~D3=0(Debugging1 예약)
                    *          셀전압 개별값은 0x60A CellMux로 이관 예정(변수 보존)
                    *--------------------------------------------------------------*/
                   //CANARegs.CellVoltTxA = (CANARegs.CellVoltTxNum+0<22) ? CANARegs.BAT80VoltageCell[CANARegs.CellVoltTxNum+0] : 0;   // TODO : [검증] 260715_Note1, 0.11 22셀 전압 0x609 송신
                   //CANARegs.CellVoltTxB = (CANARegs.CellVoltTxNum+1<22) ? CANARegs.BAT80VoltageCell[CANARegs.CellVoltTxNum+1] : 0;
                   //CANARegs.CellVoltTxC = (CANARegs.CellVoltTxNum+2<22) ? CANARegs.BAT80VoltageCell[CANARegs.CellVoltTxNum+2] : 0;
                   //CANATX(0x609,8,CANARegs.CellVoltTxNum,CANARegs.CellVoltTxA ,CANARegs.CellVoltTxB, CANARegs.CellVoltTxC );
                   //CANARegs.CellVoltTxNum +=3;
                   //if(CANARegs.CellVoltTxNum>=22)
                   //{
                   //    CANARegs.CellVoltTxNum =0;
                   //}
                   /*--------------------------------------------------------------
                    * 260901 : 0x609 R13 CellMux 통합 — Mux0~7 셀전압, Mux8~15 셀온도
                    *          byte0=Mux, byte1~2=A, byte3~4=B, byte5~6=C (셀=(Mux%8)*3+slot)
                    *          22셀이라 Mux7/15 slotC(#23) 미사용(0). BATIC_Temp는 0x602 D3로 이동.
                    *          Mux 카운터는 CellVoltTxNum(0~15) 재활용.
                    *--------------------------------------------------------------*/
                   //CANATX(0x609,8,CANARegs.BATIC_Temp,0x0000,0x0000,0x0000);   // TODO : 260901_Note1, 0.17 R12 (BATIC_Temp→0x602 D3 이동)
                   {
                       int16  celA, celB, celC;
                       Uint16 base = (CANARegs.CellVoltTxNum & 0x0007) * 3;
                       if(CANARegs.CellVoltTxNum < 8)   /* Mux0~7 : cell voltage  */
                       {
                           celA = (base+0<22) ? (int16)CANARegs.BAT80VoltageCell[base+0] : 0;
                           celB = (base+1<22) ? (int16)CANARegs.BAT80VoltageCell[base+1] : 0;
                           celC = (base+2<22) ? (int16)CANARegs.BAT80VoltageCell[base+2] : 0;
                       }
                       else                              /* Mux8~15: cell temperature */
                       {
                           celA = (base+0<22) ? (int16)CANARegs.BAT80VTemperatureCell[base+0] : 0;
                           celB = (base+1<22) ? (int16)CANARegs.BAT80VTemperatureCell[base+1] : 0;
                           celC = (base+2<22) ? (int16)CANARegs.BAT80VTemperatureCell[base+2] : 0;
                       }
                       CANATX(0x609,8,
                              (Uint16)((CANARegs.CellVoltTxNum & 0x00FF) | ((celA & 0x00FF) << 8)),   /* byte0=Mux, byte1=A_L */
                              (Uint16)(((celA >> 8) & 0x00FF) | ((celB & 0x00FF) << 8)),              /* byte2=A_H, byte3=B_L */
                              (Uint16)(((celB >> 8) & 0x00FF) | ((celC & 0x00FF) << 8)),              /* byte4=B_H, byte5=C_L */
                              (Uint16)( ((celC >> 8) & 0x00FF)) );   // TODO : [검증] 260901_Note1, 0.17 R13 0x609 CellMux 통합(byte6=C_H, byte7=0)
                       CANARegs.CellVoltTxNum++;
                       if(CANARegs.CellVoltTxNum >= 16){ CANARegs.CellVoltTxNum = 0; }
                   }
               }
       break;
       case 35:
                 /*--------------------------------------------------------------
                  * 260715 : case 35 미사용 코드 정리 (NumB write-only, 빈 if 블록)
                  *   검증 후 제거 예정
                  *--------------------------------------------------------------*/
                 //SysRegs.NumA=SysRegs.MainIsr1/300;                // TODO : [삭제] 260715_Note1, 0.11 NumB 미참조 dead
                 //SysRegs.NumB=(float32)(SysRegs.NumA*0.1);
                 //if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
                 //{
                 //}
       break;
       case 38:
               if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
               {
               }

       break;
       case 45:
               if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
               {

               }

       break;
       case 50 :
                if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
                {

                    /*--------------------------------------------------------------
                     * 260901 : 0x60A R13 — 셀온도 CellMux 폐지(0x609로 통합),
                     *          BMS_Debugging1 64bit 예약(전 바이트 0)
                     *--------------------------------------------------------------*/
                    //CANARegs.CellTempsTxA = (CANARegs.CellTempsTxNum+0<22) ? CANARegs.BAT80VTemperatureCell[CANARegs.CellTempsTxNum+0] : 0;
                    //CANARegs.CellTempsTxB = (CANARegs.CellTempsTxNum+1<22) ? CANARegs.BAT80VTemperatureCell[CANARegs.CellTempsTxNum+1] : 0;
                    //CANARegs.CellTempsTxC = (CANARegs.CellTempsTxNum+2<22) ? CANARegs.BAT80VTemperatureCell[CANARegs.CellTempsTxNum+2] : 0;
                    //CANATX(0x60A,8,(8 + CANARegs.CellTempsTxNum/3),CANARegs.CellTempsTxA ,CANARegs.CellTempsTxB, CANARegs.CellTempsTxC);
                    //CANARegs.CellTempsTxNum +=3;
                    //if(CANARegs.CellTempsTxNum>=22)
                    //{
                    //    CANARegs.CellTempsTxNum =0;
                    //}
                    /*--------------------------------------------------------------
                     * 261023 : Debugging1(0) → Timer0 PRD 온도보정 모니터링
                     *          D0-1 PRD low, D2-3 PRD high, D4-5 필터온도(0.1℃), D6-7 BATIC 원시온도(0.1℃)
                     *--------------------------------------------------------------*/
                    //CANATX(0x60A,8,0x0000,0x0000,0x0000,0x0000);   // TODO : [검증] 260901_Note1, 0.17 R13 0x60A Debugging1 예약(0)
                    CANATX(0x60A,8,
                           (unsigned int)(CpuTimer0Regs.PRD.all & 0xFFFF),
                           //(unsigned int)(CpuTimer0Regs.PRD.all >> 16),
                           (unsigned int)((SysRegs.BAT80VStateReg.bit.ClkSrcFb << 8) | (CpuTimer0Regs.PRD.all >> 16)),   // TODO : [검증] 261026_Note1, 0.28 D2=PRD 상위(항상 1), D3=ClkSrcFb
                           //(unsigned int)(int16)(TimerPrdTempLpf * 10),
                           (unsigned int)(int16)(SysRegs.TimerPrdTempLpf * 10),   // TODO : [검증] 261026_Note1, 0.28 필터 온도 SystemReg 멤버로 전환
                           (unsigned int)(int16)(SysRegs.Bat80VBATICTemperatureF * 10));   // TODO : [검증] 261023_Note1, 0.27 PRD 보정 모니터링
                }
       break;
       case 55 :
                if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
                {

                }
       break;
       default:

       break;
   }

   switch(SysRegs.SysRegTimer300msecCount)
   {

       case 50:

       break;

       case 100:
                #if DebugBoardMode == 0
                memcpy(&SysRegs.Bat80VCellTemperatureF[0],     &Slave1Regs.CellTemperatureF[0],sizeof(float32)*11);
                memcpy(&SysRegs.Bat80VCellTemperatureF[11],    &Slave2Regs.CellTemperatureF[0],sizeof(float32)*11);
                #endif
                #if DebugBoardMode != 0
                DbgRegs.CellTempF[0]=(float32)(DbgRegs.CellTemp[0]*0.1);   // TODOS 260726_Note1, 0.14 셀 01 0.1℃ to ℃
                DbgRegs.CellTempF[1]=(float32)(DbgRegs.CellTemp[1]*0.1);   // TODOS 260726_Note1, 0.14 셀 02 0.1℃ to ℃
                DbgRegs.CellTempF[2]=(float32)(DbgRegs.CellTemp[2]*0.1);   // TODOS 260726_Note1, 0.14 셀 03 0.1℃ to ℃
                DbgRegs.CellTempF[3]=(float32)(DbgRegs.CellTemp[3]*0.1);   // TODOS 260726_Note1, 0.14 셀 04 0.1℃ to ℃
                DbgRegs.CellTempF[4]=(float32)(DbgRegs.CellTemp[4]*0.1);   // TODOS 260726_Note1, 0.14 셀 05 0.1℃ to ℃
                DbgRegs.CellTempF[5]=(float32)(DbgRegs.CellTemp[5]*0.1);   // TODOS 260726_Note1, 0.14 셀 06 0.1℃ to ℃
                DbgRegs.CellTempF[6]=(float32)(DbgRegs.CellTemp[6]*0.1);   // TODOS 260726_Note1, 0.14 셀 07 0.1℃ to ℃
                DbgRegs.CellTempF[7]=(float32)(DbgRegs.CellTemp[7]*0.1);   // TODOS 260726_Note1, 0.14 셀 08 0.1℃ to ℃
                DbgRegs.CellTempF[8]=(float32)(DbgRegs.CellTemp[8]*0.1);   // TODOS 260726_Note1, 0.14 셀 09 0.1℃ to ℃
                DbgRegs.CellTempF[9]=(float32)(DbgRegs.CellTemp[9]*0.1);   // TODOS 260726_Note1, 0.14 셀 10 0.1℃ to ℃
                DbgRegs.CellTempF[10]=(float32)(DbgRegs.CellTemp[10]*0.1); // TODOS 260726_Note1, 0.14 셀 11 0.1℃ to ℃
                DbgRegs.CellTempF[11]=(float32)(DbgRegs.CellTemp[11]*0.1); // TODOS 260726_Note1, 0.14 셀 12 0.1℃ to ℃
                DbgRegs.CellTempF[12]=(float32)(DbgRegs.CellTemp[12]*0.1); // TODOS 260726_Note1, 0.14 셀 13 0.1℃ to ℃
                DbgRegs.CellTempF[13]=(float32)(DbgRegs.CellTemp[13]*0.1); // TODOS 260726_Note1, 0.14 셀 14 0.1℃ to ℃
                DbgRegs.CellTempF[14]=(float32)(DbgRegs.CellTemp[14]*0.1); // TODOS 260726_Note1, 0.14 셀 15 0.1℃ to ℃
                DbgRegs.CellTempF[15]=(float32)(DbgRegs.CellTemp[15]*0.1); // TODOS 260726_Note1, 0.14 셀 16 0.1℃ to ℃
                DbgRegs.CellTempF[16]=(float32)(DbgRegs.CellTemp[16]*0.1); // TODOS 260726_Note1, 0.14 셀 17 0.1℃ to ℃
                DbgRegs.CellTempF[17]=(float32)(DbgRegs.CellTemp[17]*0.1); // TODOS 260726_Note1, 0.14 셀 18 0.1℃ to ℃
                DbgRegs.CellTempF[18]=(float32)(DbgRegs.CellTemp[18]*0.1); // TODOS 260726_Note1, 0.14 셀 19 0.1℃ to ℃
                DbgRegs.CellTempF[19]=(float32)(DbgRegs.CellTemp[19]*0.1); // TODOS 260726_Note1, 0.14 셀 20 0.1℃ to ℃
                DbgRegs.CellTempF[20]=(float32)(DbgRegs.CellTemp[20]*0.1); // TODOS 260726_Note1, 0.14 셀 21 0.1℃ to ℃
                DbgRegs.CellTempF[21]=(float32)(DbgRegs.CellTemp[21]*0.1); // TODOS 260726_Note1, 0.14 셀 22 0.1℃ to ℃
                memcpy(&SysRegs.Bat80VCellTemperatureF[0],     &DbgRegs.CellTempF[0],sizeof(float32)*22);
                #endif
       break;

       case 120:

       break;

       case 150:
                #if DebugBoardMode == 0
                memcpy(&CANARegs.BAT80VTemperatureCell[0],     &Slave1Regs.CellTemperature[0],sizeof(int)*11);
                memcpy(&CANARegs.BAT80VTemperatureCell[11],    &Slave2Regs.CellTemperature[0],sizeof(int)*11);
                #endif
                #if DebugBoardMode != 0
                memcpy(&CANARegs.BAT80VTemperatureCell[0],     &DbgRegs.CellTemp[0],sizeof(int)*22);
                #endif

       break;   

       case 200:
                Cal80VSysTemperatureHandle(&SysRegs);
       break;

       case 250:
       break;
       default :
       break;
   }
   if(SysRegs.SysRegTimer500msecCount >SysRegTimer500msec)
   {
       SysRegs.SysRegTimer500msecCount=0;
   }
   switch(SysRegs.SysRegTimer1000msecCount)
   {
       case 1:

               if(SysRegs.BAT80VStateReg.bit.CANCOMEnable==1)
               {
                 //  CANARegs.SwVerProducttype.byte.BYTEL = Product_Type;
                 //  CANARegs.SwVerProducttype.byte.BYTEH = Product_Version;
                   CANARegs.SWTypeVer        = ComBine(Product_Version,Product_Type); 
                   CANARegs.BAT80VConfing    = ComBine(Product_SysCellVauleP,Product_SysCellVauleS);   
                   CANATX(0x600,8,CANARegs.SWTypeVer,Product_Voltage,Product_Capacity,CANARegs.BAT80VConfing);
               }

       break;
#if DebugBoardMode == 0
       case 500:
               //TimerPrdTempCompHandle();   // TODO : [검증] 261023_Note1, 0.27 BATIC 온도 연동 PRD 보정 (디버그보드는 BATIC 온도=0이라 제외)
               //if(SysRegs.BAT80VStateReg.bit.ClkSrcFb == 1) { TimerPrdTempCompHandle(); }   // TODO : [검증] 261026_Note1, 0.28 INTOSC1 폴백 시에만 온도 보정, XTAL 은 PRD 고정
               /*--------------------------------------------------------------
                * 261026 : 폴백 시 온도 보정 호출 중지 (PRD 는 초기값 80040 고정, 함수는 DSP28x_Project.c 에 존치)
                *--------------------------------------------------------------*/
               //if(SysRegs.BAT80VStateReg.bit.ClkSrcFb == 1) { TimerPrdTempCompHandle(&SysRegs); }   // TODO : [검증] 261026_Note1, 0.28 INTOSC1 폴백 시에만 온도 보정, XTAL 은 PRD 고정 (DSP28x_Project.c 이동, SystemReg 포인터 전달)
       break;
#endif
       default :
       break;
   }
   
   PrtectRelayRegs.SysFanMaxTempF=SysRegs.Bat80VCellMaxTemperatureF;
   Bat80V_FanControlHandle(&PrtectRelayRegs);
   PWRHoldHandle(&SysRegs);
   DigitalOutput(&SysRegs);

   //
    InitECan();   // TODO : [검증] 261026_Note1, 0.28 1ms ISR 말미 CAN 재초기화 활성 (사용자 결정, 사유 기재 필요)
   // Acknowledge this interrupt to receive more interrupts from group 1

   if(SysRegs.MainIsr1>3000) {SysRegs.MainIsr1=0;}
   PieCtrlRegs.PIEACK.all = PIEACK_GROUP1;
}
interrupt void ISR_CANRXINTA(void)
{
   // struct ECAN_REGS ECanaShadow;
    if(ECanaRegs.CANGIF0.bit.GMIF0 == 1)
    {
        
        CANARegs.MailBoxRxCount++;
        if(CANARegs.MailBoxRxCount>200){CANARegs.MailBoxRxCount=0;}
        if(ECanaRegs.CANRMP.bit.RMP0==1)
        {
            if(ECanaMboxes.MBOX0.MSGID.bit.STDMSGID==0x3C5)
            {
                CANARegs.MailBox0RxCount++;
                if(CANARegs.MailBox0RxCount>200){CANARegs.MailBox0RxCount=0;}
                SysRegs.Bat80VCurrentData.byte.CurrentH   = (ECanaMboxes.MBOX0.MDL.byte.BYTE0<<8)|(ECanaMboxes.MBOX0.MDL.byte.BYTE1);
                SysRegs.Bat80VCurrentData.byte.CurrentL   = (ECanaMboxes.MBOX0.MDL.byte.BYTE2<<8)|(ECanaMboxes.MBOX0.MDL.byte.BYTE3);
            }
            ECanaRegs.CANRMP.bit.RMP0 = 1;  //interrupt pending clear by writing 1
        }
        if(ECanaRegs.CANRMP.bit.RMP1==1)
        {
            if(ECanaMboxes.MBOX1.MSGID.bit.STDMSGID==0x3C3)
            {
               CANARegs.MailBox1RxCount++;
               if(CANARegs.MailBox1RxCount>200){CANARegs.MailBox1RxCount=0;}
               SysRegs.Bat12VCurrentData.byte.CurrentH   = (ECanaMboxes.MBOX1.MDL.byte.BYTE0<<8)|(ECanaMboxes.MBOX1.MDL.byte.BYTE1);
               SysRegs.Bat12VCurrentData.byte.CurrentL   = (ECanaMboxes.MBOX1.MDL.byte.BYTE2<<8)|(ECanaMboxes.MBOX1.MDL.byte.BYTE3);
      //       if(CANRXRegs.MailBox0RxCount>3000)
            }
            ECanaRegs.CANRMP.bit.RMP1 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP2==1)
        {
            if(ECanaMboxes.MBOX2.MSGID.bit.STDMSGID==0x450)
            {
                CANARegs.MailBox2RxCount++;
                if(CANARegs.MailBox2RxCount>200){CANARegs.MailBox2RxCount=0;}
                 CANARegs.PMSCMDRegs.all      =  (ECanaMboxes.MBOX2.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX2.MDL.byte.BYTE0);
                //CANRXRegs.WORD700_1          =  (ECanaMboxes.MBOX2.MDL.byte.BYTE2<<8)|(ECanaMboxes.MBOX2.MDL.byte.BYTE3);
                //CANRXRegs.WORD700_2          =  (ECanaMboxes.MBOX2.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX2.MDH.byte.BYTE4);
                //CANRXRegs.WORD700_3          =  (ECanaMboxes.MBOX2.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX2.MDH.byte.BYTE6);
                SysRegs.SysCanRxCount=0;
            }
            ECanaRegs.CANRMP.bit.RMP2 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP3==1)
        {
            if(ECanaMboxes.MBOX3.MSGID.bit.STDMSGID==0x400)
            {
                CANARegs.MailBox3RxCount++;
                if(CANARegs.MailBox3RxCount>3000){CANARegs.MailBox3RxCount=0;}
                  CANARegs.NVRSetRegs.all      =  (ECanaMboxes.MBOX3.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX3.MDL.byte.BYTE0);
                  CANARegs.NVRSocInit          =  (ECanaMboxes.MBOX3.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX3.MDL.byte.BYTE2);
                //CANRXRegs.WORD700_2          =  (ECanaMboxes.MBOX3.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX3.MDH.byte.BYTE4);
                //CANRXRegs.WORD700_3          =  (ECanaMboxes.MBOX3.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX3.MDH.byte.BYTE6);
            }
            ECanaRegs.CANRMP.bit.RMP3 = 1;
        }
#if DebugBoardMode != 0
        /* 0x401~0x406 : cell voltage mV, 0x407~0x40C : cell temperature 0.1degC */
        if(ECanaRegs.CANRMP.bit.RMP4==1)
        {
            if(ECanaMboxes.MBOX4.MSGID.bit.STDMSGID==0x401)
            {
                DbgRegs.CellVolt[0]  = (ECanaMboxes.MBOX4.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX4.MDL.byte.BYTE0);   // TODOS 260726_Note1, 0.14 셀 01
                DbgRegs.CellVolt[1]  = (ECanaMboxes.MBOX4.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX4.MDL.byte.BYTE2);   // TODOS 260726_Note1, 0.14 셀 02
                DbgRegs.CellVolt[2]  = (ECanaMboxes.MBOX4.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX4.MDH.byte.BYTE4);   // TODOS 260726_Note1, 0.14 셀 03
                DbgRegs.CellVolt[3]  = (ECanaMboxes.MBOX4.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX4.MDH.byte.BYTE6);   // TODOS 260726_Note1, 0.14 셀 04
                DbgRegs.VoltFlag.bit.Frame01 = 1;
                DbgRegs.VoltCnt++;
                if(DbgRegs.VoltCnt>200){DbgRegs.VoltCnt=0;}
            }
            ECanaRegs.CANRMP.bit.RMP4 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP5==1)
        {
            if(ECanaMboxes.MBOX5.MSGID.bit.STDMSGID==0x402)
            {
                DbgRegs.CellVolt[4]  = (ECanaMboxes.MBOX5.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX5.MDL.byte.BYTE0);   // TODOS 260726_Note1, 0.14 셀 05
                DbgRegs.CellVolt[5]  = (ECanaMboxes.MBOX5.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX5.MDL.byte.BYTE2);   // TODOS 260726_Note1, 0.14 셀 06
                DbgRegs.CellVolt[6]  = (ECanaMboxes.MBOX5.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX5.MDH.byte.BYTE4);   // TODOS 260726_Note1, 0.14 셀 07
                DbgRegs.CellVolt[7]  = (ECanaMboxes.MBOX5.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX5.MDH.byte.BYTE6);   // TODOS 260726_Note1, 0.14 셀 08
                DbgRegs.VoltFlag.bit.Frame02 = 1;
            }
            ECanaRegs.CANRMP.bit.RMP5 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP6==1)
        {
            if(ECanaMboxes.MBOX6.MSGID.bit.STDMSGID==0x403)
            {
                DbgRegs.CellVolt[8]  = (ECanaMboxes.MBOX6.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX6.MDL.byte.BYTE0);   // TODOS 260726_Note1, 0.14 셀 09
                DbgRegs.CellVolt[9]  = (ECanaMboxes.MBOX6.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX6.MDL.byte.BYTE2);   // TODOS 260726_Note1, 0.14 셀 10
                DbgRegs.CellVolt[10] = (ECanaMboxes.MBOX6.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX6.MDH.byte.BYTE4);   // TODOS 260726_Note1, 0.14 셀 11
                DbgRegs.CellVolt[11] = (ECanaMboxes.MBOX6.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX6.MDH.byte.BYTE6);   // TODOS 260726_Note1, 0.14 셀 12
                DbgRegs.VoltFlag.bit.Frame03 = 1;
            }
            ECanaRegs.CANRMP.bit.RMP6 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP7==1)
        {
            if(ECanaMboxes.MBOX7.MSGID.bit.STDMSGID==0x404)
            {
                DbgRegs.CellVolt[12] = (ECanaMboxes.MBOX7.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX7.MDL.byte.BYTE0);   // TODOS 260726_Note1, 0.14 셀 13
                DbgRegs.CellVolt[13] = (ECanaMboxes.MBOX7.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX7.MDL.byte.BYTE2);   // TODOS 260726_Note1, 0.14 셀 14
                DbgRegs.CellVolt[14] = (ECanaMboxes.MBOX7.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX7.MDH.byte.BYTE4);   // TODOS 260726_Note1, 0.14 셀 15
                DbgRegs.CellVolt[15] = (ECanaMboxes.MBOX7.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX7.MDH.byte.BYTE6);   // TODOS 260726_Note1, 0.14 셀 16
                DbgRegs.VoltFlag.bit.Frame04 = 1;
            }
            ECanaRegs.CANRMP.bit.RMP7 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP8==1)
        {
            if(ECanaMboxes.MBOX8.MSGID.bit.STDMSGID==0x405)
            {
                DbgRegs.CellVolt[16] = (ECanaMboxes.MBOX8.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX8.MDL.byte.BYTE0);   // TODOS 260726_Note1, 0.14 셀 17
                DbgRegs.CellVolt[17] = (ECanaMboxes.MBOX8.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX8.MDL.byte.BYTE2);   // TODOS 260726_Note1, 0.14 셀 18
                DbgRegs.CellVolt[18] = (ECanaMboxes.MBOX8.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX8.MDH.byte.BYTE4);   // TODOS 260726_Note1, 0.14 셀 19
                DbgRegs.CellVolt[19] = (ECanaMboxes.MBOX8.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX8.MDH.byte.BYTE6);   // TODOS 260726_Note1, 0.14 셀 20
                DbgRegs.VoltFlag.bit.Frame05 = 1;
            }
            ECanaRegs.CANRMP.bit.RMP8 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP9==1)
        {
            if(ECanaMboxes.MBOX9.MSGID.bit.STDMSGID==0x406)
            {
                DbgRegs.CellVolt[20] = (ECanaMboxes.MBOX9.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX9.MDL.byte.BYTE0);   // TODOS 260726_Note1, 0.14 셀 21
                DbgRegs.CellVolt[21] = (ECanaMboxes.MBOX9.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX9.MDL.byte.BYTE2);   // TODOS 260726_Note1, 0.14 셀 22 (BYTE4~7 Rsvd)
                DbgRegs.VoltFlag.bit.Frame06 = 1;
            }
            ECanaRegs.CANRMP.bit.RMP9 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP10==1)
        {
            if(ECanaMboxes.MBOX10.MSGID.bit.STDMSGID==0x407)
            {
                DbgRegs.CellTemp[0]  = (int16)((ECanaMboxes.MBOX10.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX10.MDL.byte.BYTE0));   // TODOS 260726_Note1, 0.14 온도 01
                DbgRegs.CellTemp[1]  = (int16)((ECanaMboxes.MBOX10.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX10.MDL.byte.BYTE2));   // TODOS 260726_Note1, 0.14 온도 02
                DbgRegs.CellTemp[2]  = (int16)((ECanaMboxes.MBOX10.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX10.MDH.byte.BYTE4));   // TODOS 260726_Note1, 0.14 온도 03
                DbgRegs.CellTemp[3]  = (int16)((ECanaMboxes.MBOX10.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX10.MDH.byte.BYTE6));   // TODOS 260726_Note1, 0.14 온도 04
                DbgRegs.TempFlag.bit.Frame01 = 1;
                DbgRegs.TempCnt++;
                if(DbgRegs.TempCnt>200){DbgRegs.TempCnt=0;}
            }
            ECanaRegs.CANRMP.bit.RMP10 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP11==1)
        {
            if(ECanaMboxes.MBOX11.MSGID.bit.STDMSGID==0x408)
            {
                DbgRegs.CellTemp[4]  = (int16)((ECanaMboxes.MBOX11.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX11.MDL.byte.BYTE0));   // TODOS 260726_Note1, 0.14 온도 05
                DbgRegs.CellTemp[5]  = (int16)((ECanaMboxes.MBOX11.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX11.MDL.byte.BYTE2));   // TODOS 260726_Note1, 0.14 온도 06
                DbgRegs.CellTemp[6]  = (int16)((ECanaMboxes.MBOX11.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX11.MDH.byte.BYTE4));   // TODOS 260726_Note1, 0.14 온도 07
                DbgRegs.CellTemp[7]  = (int16)((ECanaMboxes.MBOX11.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX11.MDH.byte.BYTE6));   // TODOS 260726_Note1, 0.14 온도 08
                DbgRegs.TempFlag.bit.Frame02 = 1;
            }
            ECanaRegs.CANRMP.bit.RMP11 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP12==1)
        {
            if(ECanaMboxes.MBOX12.MSGID.bit.STDMSGID==0x409)
            {
                DbgRegs.CellTemp[8]  = (int16)((ECanaMboxes.MBOX12.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX12.MDL.byte.BYTE0));   // TODOS 260726_Note1, 0.14 온도 09
                DbgRegs.CellTemp[9]  = (int16)((ECanaMboxes.MBOX12.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX12.MDL.byte.BYTE2));   // TODOS 260726_Note1, 0.14 온도 10
                DbgRegs.CellTemp[10] = (int16)((ECanaMboxes.MBOX12.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX12.MDH.byte.BYTE4));   // TODOS 260726_Note1, 0.14 온도 11
                DbgRegs.CellTemp[11] = (int16)((ECanaMboxes.MBOX12.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX12.MDH.byte.BYTE6));   // TODOS 260726_Note1, 0.14 온도 12
                DbgRegs.TempFlag.bit.Frame03 = 1;
            }
            ECanaRegs.CANRMP.bit.RMP12 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP13==1)
        {
            if(ECanaMboxes.MBOX13.MSGID.bit.STDMSGID==0x40A)
            {
                DbgRegs.CellTemp[12] = (int16)((ECanaMboxes.MBOX13.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX13.MDL.byte.BYTE0));   // TODOS 260726_Note1, 0.14 온도 13
                DbgRegs.CellTemp[13] = (int16)((ECanaMboxes.MBOX13.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX13.MDL.byte.BYTE2));   // TODOS 260726_Note1, 0.14 온도 14
                DbgRegs.CellTemp[14] = (int16)((ECanaMboxes.MBOX13.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX13.MDH.byte.BYTE4));   // TODOS 260726_Note1, 0.14 온도 15
                DbgRegs.CellTemp[15] = (int16)((ECanaMboxes.MBOX13.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX13.MDH.byte.BYTE6));   // TODOS 260726_Note1, 0.14 온도 16
                DbgRegs.TempFlag.bit.Frame04 = 1;
            }
            ECanaRegs.CANRMP.bit.RMP13 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP14==1)
        {
            if(ECanaMboxes.MBOX14.MSGID.bit.STDMSGID==0x40B)
            {
                DbgRegs.CellTemp[16] = (int16)((ECanaMboxes.MBOX14.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX14.MDL.byte.BYTE0));   // TODOS 260726_Note1, 0.14 온도 17
                DbgRegs.CellTemp[17] = (int16)((ECanaMboxes.MBOX14.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX14.MDL.byte.BYTE2));   // TODOS 260726_Note1, 0.14 온도 18
                DbgRegs.CellTemp[18] = (int16)((ECanaMboxes.MBOX14.MDH.byte.BYTE5<<8)|(ECanaMboxes.MBOX14.MDH.byte.BYTE4));   // TODOS 260726_Note1, 0.14 온도 19
                DbgRegs.CellTemp[19] = (int16)((ECanaMboxes.MBOX14.MDH.byte.BYTE7<<8)|(ECanaMboxes.MBOX14.MDH.byte.BYTE6));   // TODOS 260726_Note1, 0.14 온도 20
                DbgRegs.TempFlag.bit.Frame05 = 1;
            }
            ECanaRegs.CANRMP.bit.RMP14 = 1;
        }
        if(ECanaRegs.CANRMP.bit.RMP15==1)
        {
            if(ECanaMboxes.MBOX15.MSGID.bit.STDMSGID==0x40C)
            {
                DbgRegs.CellTemp[20] = (int16)((ECanaMboxes.MBOX15.MDL.byte.BYTE1<<8)|(ECanaMboxes.MBOX15.MDL.byte.BYTE0));   // TODOS 260726_Note1, 0.14 온도 21
                DbgRegs.CellTemp[21] = (int16)((ECanaMboxes.MBOX15.MDL.byte.BYTE3<<8)|(ECanaMboxes.MBOX15.MDL.byte.BYTE2));   // TODOS 260726_Note1, 0.14 온도 22 (BYTE4~7 Rsvd)
                DbgRegs.TempFlag.bit.Frame06 = 1;
            }
            ECanaRegs.CANRMP.bit.RMP15 = 1;
        }
#endif
    }
   // ECanaShadow.CANRMP.all = 0;
   // ECanaRegs.CANRMP.all = ECanaShadow.CANRMP.all ;
    ECanaRegs.CANGIF0.all = ECanaRegs.CANGIF0.all;
    ECanaRegs.CANGIF1.all = ECanaRegs.CANGIF1.all;
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP9;

}//EOF


