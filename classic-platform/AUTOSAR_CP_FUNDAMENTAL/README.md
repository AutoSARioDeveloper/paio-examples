# AUTOSAR_CP_FUNDAMENTAL — Classic Platform 데모

ECU 하나, CAN 버스 하나 (500 kbit/s) 위의 SW-C 세 개가 받은 값을 처리해 명령을 보낸다. PAIO 로 설계하고
PRTE 로 코드를 생성해 PRTE vECU 에서 빌드·실행한다. ECU 는 멈출 때까지 계속 동작한다.

```
FrmSensorValue 0x100 ─┐
                      ├─> Sensor ──> Processor ──> Actuator ──> FrmActuatorCommand 0x200
FrmSensorCalibration 0x101 ┘
```

| 프레임 | ID | 주기 | 방향 | 시그널 (리틀 엔디언, 바이트 0 부터) |
|---|---|---|---|---|
| FrmSensorValue | 0x100 | 100 ms | 수신 | SensorRaw (sint16, 0.01), SensorAlive (uint8) |
| FrmSensorCalibration | 0x101 | 1 s | 수신 | CalibGain (uint16, 0.001), CalibOffset (sint16, 0.01) |
| FrmActuatorCommand | 0x200 | 100 ms | 송신 | ActuatorState (uint8: 0 OFF, 1 ON, 2 FAULT), ActuatorLevel (sint16, 0.01), ActuatorAlive (uint8) |

| SW-C | 하는 일 (100 ms 마다, Sensor → Processor → Actuator 순서) |
|---|---|
| Sensor | value = raw x gain / 1000 + offset. 0x100 이 0.5 s 넘게 안 오면 (RpSensorRaw 의 alive timeout) 또는 alive 카운터가 600 ms 동안 그대로면 무효 |
| Processor | 유효한 값 8 개의 이동평균, 4 개가 모이면 유효. 입력이 무효가 되면 처음부터 다시 모음 |
| Actuator | 평균 50.00 이상이면 ON, 45.00 이하면 OFF (히스테리시스 5.00), 평균이 무효면 FAULT (level 0). 매 주기 0x200 을 보냄 |

로그: SW-C 는 Dlt 서비스 포트 (`RpDltLog`) 로 쓰고, Dlt 가 그 프레임을 vECU Console 에 넘겨 한 줄씩
출력한다 (앱 ID SENS / PROC / ACTU, 컨텍스트 DATA). Dlt 가 아직 없거나 쓸 수 없는 때 (main, Os 훅, Det 오류
훅, EcuM 오류 훅과 전원 차단) 는 통합 코드가 Console 부트 마커로 직접 출력한다. 상태가 바뀔 때 한 줄, 그리고
SW-C 마다 1 초에 한 줄 상태를 쓴다.

## 실행 (PAIO)

1. PAIO 에서 이 폴더를 연다.
2. (확인용) Editor 뷰 MODULE 의 Configuration 을 열고 ECU 줄의 PRTE Auto Configuration (새로 고침 아이콘) 을 누른다.
   창 위의 `Not imported: NvM, WdgM, Gpt, Wdg, WdgIf, Fee, MemIf, Mem, MemAcc` 는 이 데모가 쓰지 않아
   가져오지 않은 모듈이다. 그 아래 `The configuration already follows the design.` 이 보이고 Apply 는
   꺼진다. Cancel (또는 Esc) 로 닫는다.
3. Editor 뷰 DESIGN 머리의 PRTE Code Generation 아이콘 → Target ECU 에 ECU → Generate. `88 file(s)
   generated under code/ECU/` 로 끝난다. `code/ECU/src`, `code/ECU/include` 의 코드는 개발자 소유라
   생성기가 덮어쓰지 않는다 (`gen/` 만 다시 쓴다).
4. vECU 뷰의 PRTE vECU 카드 → OPEN → 이미지 `pars.popcornsar.com/prte/vecu:PRTE_vECU_26.12.07_x64` 를 확인하고 누르면
   컨테이너 창이 따로 열린다.
5. 컨테이너 창 Explorer 의 `code/ECU` 우클릭 → Build ECU → Run ECU. Run ECU 의 기본 실행 환경
   `PRTE_CAN_IFACE=udp` 로 ECU 가 vECU 의 UDP CAN 버스 (239.192.80.1:5480) 에 붙는다.
6. 컨테이너 터미널에서 프레임을 보낸다:
   ```sh
   sh tools/can-stimulus.sh                     # SensorRaw 20.00 .. 80.00 삼각파, 한 주기 24 s
   GAIN=1500 OFFSET=-500 sh tools/can-stimulus.sh   # 보정값을 바꿔 보냄
   FREEZE_ALIVE=1 sh tools/can-stimulus.sh      # alive 카운터 고정: Sensor 가 무효로 판정
   ```
   Ctrl+C 로 멈추면 0.5 s 뒤 Sensor 가 timeout 을 보고하고 Actuator 가 FAULT 로 간다. 다시 보내면 스스로
   복구한다. ECU 가 보내는 명령은 다른 터미널에서 `prte-canbus dump udp` 로 본다.
7. Stop ECU 로 멈춘다 (ECU RUNS 에 `stopped (SIGTERM)`).

PAIO 없이 컨테이너 터미널에서도 된다: `prte build code/ECU`, 그리고 `PRTE_CAN_IFACE=udp prte run code/ECU`.

## 출력 예 (PRTE vECU 에서 측정, 2026-11-25)

평균값은 자극을 시작한 시점에 따라 조금 다르다.

```
... CPFD SENS DATA log info V 5 [Sensor started gain 1000 offset 0]
... CPFD PROC DATA log info V 5 [Processor started window 8 minimum 4]
... CPFD ACTU DATA log info V 5 [Actuator started in FAULT on 5000 off 4500]
... CPFD SENS DATA log warn V 1 [input invalid: no FrmSensorValue received yet]
... CPFD SENS DATA log warn V 1 [input invalid: FrmSensorValue timeout]
... CPFD SENS DATA log info V 5 [input valid raw 2000 alive 0]
... CPFD PROC DATA log info V 5 [average valid average 2075 samples 4]
... CPFD ACTU DATA log info V 6 [state FAULT -> OFF average 2075]
... CPFD ACTU DATA log info V 6 [state OFF -> ON average 5025]
... CPFD SENS DATA log warn V 1 [input invalid: FrmSensorValue timeout]
... CPFD PROC DATA log warn V 1 [average invalid: sensor value invalid]
... CPFD ACTU DATA log warn V 4 [state ON -> FAULT]
```

## 구성 메모

- 모듈: Os, Rte, EcuC, Com, PduR, LSduR, Can, CanIf, CanSM, ComM, EcuM, BswM, Dlt, Det, Mcu. BSW 구성은
  PRTE AUTO CONFIGURATION 이 설계에서 쓰고, 설계에 없는 값 (EcuM 초기화 목록, BswM 규칙, Dlt 채널, Mcu 클럭,
  Os 훅 등) 은 사용자가 넣은 값이다.
- I-PDU 그룹: 수신 IpgEcuRx (0x100, 0x101), 송신 IpgEcuTx (0x200). BswM 이 기동 액션 목록에서 두 그룹을
  시작한다. 그룹에 든 I-PDU 는 시작된 그룹 안에서만 수신 데드라인이 감시된다 (SWS_Com_00772). 그룹 없는
  I-PDU 도 규격상 Com_Init 에서 감시가 켜져야 하는데 (SWS_Com_00840), PRTE e4407d19 의 라이브러리는 결함으로
  켜지 않았고 ca5366b1d (증분 168) 에서 고쳐졌다 (PAIO 원장 `doc/prte-sync/ledger.md` 의 Q-COM-GROUPLESS-RXDM).
- BswM 기동 순서 (ECUM_STATE_STARTUP): 통신 스택 초기화 → I-PDU 그룹 시작 → Rte_Start → CAN 채널 통신 허용
  → FULL 통신 요청 → RUN 요청.
- `gen/` 은 PRTE 26.12.07 릴리즈 (태그 R2511-v261207, fd0b07e7c) 생성기 26.12.7 (GENERATOR_BUILD 1f20a24d…) 의 출력이다. vECU 이미지의 SDK 검사는 생성기
  빌드가 같은 이미지에서만 빌드를 허용한다. 위의 출력 예는 그 생성기와 짝인 이미지
  `pars.popcornsar.com/prte/vecu:PRTE_vECU_26.12.07_x64` (`.devcontainer/prte-vecu/devcontainer.json`, 이미지 ID f71033d804f3) 에서
  측정했다. 다른 이미지를 쓰려면 그 이미지와 짝인 생성기의 PAIO 로 3 단계 (Code Generation) 를 다시 한다.
