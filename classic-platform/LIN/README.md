# LIN — Classic Platform LIN 마스터와 슬레이브 둘, CAN 진단 게이트웨이 예제

차체 실내등을 예로 든 LIN 클러스터 LinBody (19.2 kbit/s, LIN 2.2) 하나에 ECU 세 개가 있다. BCM 이 LIN 마스터이고,
SWITCH (스위치 패널, NAD 10) 와 LAMP (실내등, NAD 11) 가 슬레이브다. BCM 은 CAN 버스 DiagCan (500 kbit/s) 에도 붙어
있어서, CAN 테스터의 진단 요청을 LinTp 로 SWITCH 에 넘기고 응답을 CanTp 로 돌려준다. PAIO 로 설계하고 PRTE AUTO
CONFIGURATION 으로 BSW 를 구성했으며 PRTE 로 코드를 생성했다. 네트워크 값 (식별자, 길이, 체크섬, 스케줄 테이블, 슬레이브
속성, LinTp / CanTp 값, 게이트웨이) 은 PRTE 예제 lin_node_master, lin_node_slave_a, lin_node_slave_b 를 따랐다.

```
                    LinBody (LIN)                                               DiagCan (CAN)
BCM (SwcLightManager)  ── FrmLightCommand 0x10 ──────────>  SWITCH, LAMP        테스터 ── 0x7E0 ──> BCM
BCM (SwcNodeMonitor)   ── FrmRequestSporadic: 0x11 / 0x12 ─> SWITCH / LAMP      테스터 <── 0x7E8 ── BCM
BCM                    <── FrmSwitchStatus 0x20 ─────────── SWITCH (SwcSwitchInput)
BCM                    <── FrmLampStatus   0x21 ─────────── LAMP (SwcLampDriver)
SWITCH (SwcSwitchInput) ── FrmSwitchToLamp 0x22 ──────────> LAMP (SwcLampDriver)
BCM                    <── FrmBodyEvent 0x30: 0x31 / 0x32 ─ SWITCH (SwcSwitchInput) / LAMP (SwcLampSupervisor)
BCM (LinTp)            ── MRF 0x3C ──> SWITCH (Dcm)  ── SRF 0x3D ──> BCM (LinTp)
```

| 프레임 | ID | 길이 | 보냄 → 받음 | 시그널 | 종류 |
|---|---|---|---|---|---|
| FrmLightCommand | 0x10 | 2 | BCM → SWITCH, LAMP | LightMode (uint8, 0 OFF / 1 DOOR / 2 ON), CommandCounter (uint8) | 무조건, 체크섬 enhanced |
| FrmBacklightRequest | 0x11 | 1 | BCM → SWITCH | BacklightLevel (uint8, %) | 산발 프레임의 대체 1순위 |
| FrmSelfTestRequest | 0x12 | 1 | BCM → LAMP | SelfTestCode (uint8) | 산발 프레임의 대체 2순위 |
| FrmSwitchStatus | 0x20 | 2 | SWITCH → BCM | SwitchPosition (uint8), SwitchResponseError (1 bit, 비트 8) | 무조건 |
| FrmLampStatus | 0x21 | 2 | LAMP → BCM | LampBrightness (uint8, %), LampResponseError (1 bit, 비트 8) | 무조건 |
| FrmSwitchToLamp | 0x22 | 1 | SWITCH → LAMP | DimRequest (uint8, %) | 무조건, 슬레이브끼리 |
| FrmBodyEvent | 0x30 | 2 | SWITCH 또는 LAMP → BCM | 바이트 0 은 응답한 프레임의 PID, 바이트 1 이 코드 | 이벤트 트리거, 충돌 해소 테이블 CollisionResolving |
| FrmSwitchEvent | 0x31 | 2 | SWITCH → BCM | ButtonCode (uint8, 비트 8) | FrmBodyEvent 의 관련 프레임 |
| FrmLampEvent | 0x32 | 2 | LAMP → BCM | LampFaultCode (uint8, 비트 8) | FrmBodyEvent 의 관련 프레임 |
| FrmRequestSporadic | - | 8 | BCM | 0x11, 0x12 중 갱신된 것 | 산발 |
| FrmMasterRequest | 0x3C | 8 | BCM → SWITCH | LinTp 요청 (NAD 10) | MRF, 체크섬 classic |
| FrmSlaveResponse | 0x3D | 8 | SWITCH → BCM | LinTp 응답 | SRF, 체크섬 classic |
| FrmDiagRequest | 0x7E0 | 8 | 테스터 → BCM | CanTp 요청 | DiagCan |
| FrmDiagResponse | 0x7E8 | 8 | BCM → 테스터 | CanTp 응답 | DiagCan |

| 스케줄 테이블 | 모드 | 항목 (각 10 ms, 진단은 20 ms) |
|---|---|---|
| NormalTable | RUN-CONTINUOUS | 0x10, 0x20, 0x21, 0x30, 산발 슬롯, 0x22 |
| CollisionResolving | RUN-ONCE | 0x31, 0x32 (이벤트 응답이 부딪히면) |
| MasterRequestTable | RUN-CONTINUOUS | MRF 0x3C |
| SlaveResponseTable | RUN-CONTINUOUS | SRF 0x3D |

| SW-C | 하는 일 |
|---|---|
| SwcLightManager (BCM) | SWITCH 의 스위치 위치를 받아 조명 모드로 삼고, 모드와 카운터를 10 ms 마다 FrmLightCommand 로 보낸다. 1 초마다 상태 줄 (위치, 모드, LAMP 밝기) 을 쓴다 |
| SwcNodeMonitor (BCM) | 두 슬레이브의 response_error 비트와 이벤트 (버튼, 자가 진단 결과) 를 알린다. 3 초마다 백라이트 레벨 (20, 50, 80 %) 을, 10 초마다 (처음은 2 초 뒤) 자가 진단 번호를 한 번씩 쓴다: 둘 다 TRIGGERED 시그널이라 산발 슬롯으로 나간다 |
| SwcSwitchInput (SWITCH) | 스위치를 흉내 낸다: 5 초마다 위치가 OFF, DOOR, ON 으로 바뀌고, 바뀔 때마다 버튼 이벤트 코드 0x10 + 위치를 한 번 쓴다 (이벤트 트리거 슬롯의 0x31). ON 에서 2.5 초가 지나면 LAMP 에 바로 60 % 디밍 요청을 보낸다 |
| SwcBacklight (SWITCH) | BCM 의 조명 모드와 백라이트 요청을 받아 패널을 밝힌다. 명령 프레임이 멈추고 다시 오는 것을 알린다 |
| SwcLampDriver (LAMP) | 조명 모드 (OFF 0 %, DOOR 30 %, ON 100 %, ON 에서 디밍 요청이 있으면 그 값) 쪽으로 밝기를 10 ms 마다 1 % 씩 옮겨 보내고, 목표에 닿으면 걸린 시간을 알린다 |
| SwcLampSupervisor (LAMP) | BCM 이 요청한 자가 진단을 200 ms 뒤 끝내고 결과 코드 0x80 + 번호를 한 번 쓴다 (이벤트 트리거 슬롯의 0x32) |

## LIN 설계

- LinBody: BCM 의 LIN 마스터 컨트롤러 (time base 10 ms, jitter 0.1 ms), 슬레이브 설정 둘 (SWITCH: NAD 10, supplier 0x50,
  function 0x0A01; LAMP: NAD 11, function 0x0B01; 둘 다 variant 1, LIN 2.2, 순서 있는 설정 가능 프레임 목록). 슬레이브
  커넥터마다 initial NAD 와 순서 있는 설정 가능 프레임, 슬레이브 컨트롤러의 response_error 시그널.
- 진단: LIN-TP-CONFIG (BCM 과 SWITCH 의 LinTp 노드, NAD 10, P2 0.5 s, P2max 2 s) 와 CAN-TP-CONFIG (BCM 0x7E0, 테스터
  0xE00), BCM 의 GATEWAY 가 CAN 요청 DCM-I-PDU 를 LIN 요청으로, LIN 응답을 CAN 응답으로 잇는다. BCM 에는 Dcm 이 없다
  (진단을 받지 않고 넘기기만 한다). SWITCH 의 Dcm 은 UDS on LIN: Default / Extended 세션, DiagnosticSessionControl 과
  ReadDataByIdentifier 0xF190 (VIN, 개발자 코드 `DcmUser_ReadVin`).

## PRTE AUTO CONFIGURATION 이 쓰는 것과 사용자가 넣는 것

- PRTE AUTO CONFIGURATION: Lin, LinIf (스케줄 테이블, 산발과 이벤트 프레임, MRF / SRF), LinSM, LinTp (BCM, SWITCH), Can,
  CanIf, CanSM, CanTp (BCM), Com, ComM 채널, PduR (BCM 의 TP 게이트웨이 경로 둘과 버퍼 포함), EcuC, LSduR, EcuM 초기화
  목록 Zero 와 One 의 항목, 그리고 BCM BswM 의 LinTp 스케줄 전환: 진단 요청이면 MasterRequestTable, 진단 응답이면
  SlaveResponseTable, 끝나면 (그리고 LinSM 이 FULL 통신이 되면) NormalTable.
- 사용자 (ECUC 편집기): CAN 예제와 같은 EcuM (BswM 이 ECUM_STATE_STARTUP 에서 초기화할 통신 스택 목록, PRTE LIN 예제의 순서),
  Mcu, Os, Rte, Det, Dlt 값 (Os 에는 LIN 채널의 인터럽트 `LinIsr_0`, 카테고리 2, 소스 13: vECU 의 LIN 드라이버는 이 인터럽트에서만 헤더와
  응답을 처리하므로 없으면 슬레이브가 헤더에 답하지 않는다; PRTE LIN 예제 셋과 같은 값), BswM 이 FULL 통신을 요청할 ComM 사용자 UsrBswM, BCM 의 CanTp 일반 값 (패딩 0xCC) 과 TP
  게이트웨이 경로의 PduRQueueDepth 1 (PRTE lin_node_master 의 값), BCM 의 CAN 값, SWITCH 의 Dcm (PRTE lin_node_slave_a 의 값).

## 실행

1. PRTE vECU 를 연다 (vECU 뷰의 PRTE vECU 카드 OPEN).
2. 컨테이너 창에서 BCM, SWITCH, LAMP 를 각각 Build ECU, Run ECU 한다 (기본 UDP 버스: LIN 은 `PRTE_LIN_IFACE=udp`, BCM 의
   CAN 은 `PRTE_CAN_IFACE=udp`).
3. 컨테이너 터미널에서 `sh tools/lin-monitor.sh` 를 실행한다.
4. 다른 터미널에서 `sh tools/diag-request.sh 22F190` 으로 SWITCH 의 VIN 을 읽는다 (`1003`, `1001` 로 세션 전환).

## 확인할 것

- 0x10, 0x20, 0x21, 0x22 는 NormalTable 을 따라 늘 오간다 (`lin-monitor.sh` 의 1 초 줄).
- 3 초마다 산발 슬롯에 0x11 이, 10 초마다 0x12 가 실린다. 스위치가 바뀔 때마다 이벤트 슬롯 0x30 에 SWITCH 의 0x31 이,
  자가 진단이 끝날 때마다 LAMP 의 0x32 가 실린다 (`lin-monitor.sh` 의 `event 0x30` 줄).
- `diag-request.sh 22F190` 이 `VIN PAIOLINSWITCH0001` 을 출력한다. 그동안 LIN 에는 MRF 0x3C 와 SRF 0x3D 가 오간다.
- vECU 콘솔: BCM 의 `switch position of SWITCH`, `button event of SWITCH`, `self test result of LAMP`, SWITCH 의
  `backlight request of BCM`, LAMP 의 `self test requested by BCM` 과 `lamp reached its target`.
