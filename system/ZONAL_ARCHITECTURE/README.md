# ZONAL_ARCHITECTURE: Zonal Architecture 예제 (AP HPC 하나, CP Zone 셋, CP 엣지 ECU 일곱, SOME/IP, CAN FD)

차체 제어 (BCM) 기능을 Zone 셋이 서비스로 제공하고, HPC 하나가 그 서비스를 구독해 종합하고 판단하는
Zonal Architecture 예제다. Zone 셋 (WestZone, EastZone, SouthZone) 은 AUTOSAR Classic Platform (PRTE),
HPC VehicleComputer 는 AUTOSAR Adaptive Platform (PARA) 이고, 둘은 이더넷 위의 SOME/IP 와 SOME/IP-SD 로
통신한다. 서비스 인터페이스는 COVESA VSS 6.1 의 차체 범위 (Vehicle.Body 전체와 Vehicle.Cabin 의 문, 창, 차양,
조명, 선루프, 룸미러, 컨버터블, 창 잠금, 전원 최적화, 차량 속성) 를 옮겼고, Zone 이 쓰는 CP 인터페이스
(sender-receiver, client-server, InterfaceMapping) 는 그 서비스 인터페이스에서 파생했다.

전기차의 에너지, 구동, 섀시는 Zone 마다 CAN FD 버스 하나에 붙은 엣지 ECU 일곱 (AUTOSAR Classic Platform) 이
맡는다. West 에 앞 구동 유닛, 전동 조향, 통합 제동, East 에 배터리 관리, 충전 제어, South 에 뒤 구동 유닛, 전동
주차 브레이크. Zone 은 엣지 ECU 의 CAN 신호와 HPC 의 SOME/IP 서비스 (DriveMotor, TractionBattery, BatteryCharging,
SteeringSystem, BrakeSystem, ParkingBrake) 사이를 옮기고, HPC 의 VehicleMotionController 와 EnergyManager 가 주행과
에너지를 판단한다. 데이터는 VSS 6.1 에 있으면 VSS, 없으면 CAAM SDV API v3.0 (모터 모드, 고전압 상태, 충전 표시,
EPB 상태, 오버레이 토크) 을 따른다. 배치의 근거 (Rivian Gen 2 의 Zone 셋과 전용 BMS, 구동 유닛 ECU, Tesla Model 3 의
CAN ECU, TI 와 Aptiv 의 Zone 컨트롤러 자료) 는 요구사항 SyRS_ZonalChassisEnergy 의 ce.edges 에 있다.

## 사용 방법

필요한 것은 Docker Desktop 과 이미지 둘이다.

| vECU | 이미지 |
|---|---|
| PRTE vECU | `pars.popcornsar.com/prte/vecu:PRTE_vECU_26.12.07_x64` |
| PARA vECU | `pars.popcornsar.com/para-trial/para-r2511-rs:PARA_vECU_26.12.08_x64` |

`code/` 에 생성 코드와 개발자 코드가 들어 있다. 코드를 다시 생성했으면 PARA vECU 창 터미널에서
`sh solution/apply-user-code.sh` 를 실행한다.

### Network Simulation 으로 실행 (노드 열하나 모두 vECU)

`simulation/Communication.sim.json` 은 노드 열하나의 Runs As 를 모두 vECU 로 둔다. Zone 셋과 엣지 ECU 일곱은 PRTE
vECU 컨테이너에서, VehicleComputer 는 PARA vECU 컨테이너에서 빌드한 프로그램으로 돈다. 버스 (ZonalBackbone 과 CAN FD
버스 셋) 는 시뮬레이션이 잇는다. RUN ENVIRONMENT 와 `tools/zonal-wire.sh` 는 쓰지 않는다. 시나리오는 개발자 코드가
돌리므로 STIMULI 는 비어 있다.

1. PAIO 로 이 폴더를 연다.
2. vECU 뷰에서 PRTE vECU 카드의 OPEN 을 누른다. 이미지를 고르고 Open in Container 를 누른다. PRTE vECU 창의
   Explorer 에서 `code` 의 Zone 셋과 엣지 ECU 일곱을 차례로 오른쪽 클릭하고 Build ECU 를 누른다.
3. 처음 창의 vECU 뷰에서 PARA vECU 카드의 OPEN 을 누른다. PARA vECU 창에서 VehicleComputer 를 Build ECU 한다.
4. 처음 창의 Editor 뷰에서 SIMULATION 의 Communication 을 연다. TOPOLOGY 에서 노드를 고르면 Runs As 가 vECU 다.
5. 실행 버튼을 누른다. SEQUENCE 에서 SOME/IP 와 CAN FD 메시지를, 노드의 VECU 에서 Console 을 누르면 그 노드의
   출력을 본다. 실행 버튼을 다시 누르면 멈추고, 기록은 `simulation/traces/<시각>/` 에 남는다.

### 두 vECU 창에서 직접 실행

1. PAIO 로 이 폴더를 연다.

2. vECU 뷰에서 PRTE vECU 카드의 OPEN 을 누른다. 이미지를 고르고 Open in Container 를 누른다. PRTE vECU 창이
   새로 열린다.

3. 처음 창의 vECU 뷰에서 PARA vECU 카드의 OPEN 을 누른다. 이미지를 고르고 Open in Container 를 누른다. PARA vECU
   창이 새로 열린다.

4. Explorer 의 `code` 에서 노드를 오른쪽 클릭하고 Build ECU 를 누른다. PRTE vECU 창에서는 WestZone, EastZone,
   SouthZone 과 엣지 ECU 일곱, PARA vECU 창에서는 VehicleComputer 를 빌드한다.

5. PRTE vECU 창의 Explorer 에서 노드를 오른쪽 클릭하고 ECU Settings… 를 누른다. RUN ENVIRONMENT 에 아래 값을
   넣고 Save 를 누른다. Zone 의 CAN FD 버스는 UDP 멀티캐스트 그룹 하나씩이다.

   | 노드 | RUN ENVIRONMENT |
   |---|---|
   | WestZone | `PRTE_ETH_IFACE=tap0`, `PRTE_CAN_IFACE=udp://239.192.80.1:5481` |
   | EastZone | `PRTE_ETH_IFACE=tap1`, `PRTE_CAN_IFACE=udp://239.192.80.1:5482` |
   | SouthZone | `PRTE_ETH_IFACE=tap2`, `PRTE_CAN_IFACE=udp://239.192.80.1:5483` |
   | FrontDriveUnit, PowerSteering, BrakeControl | `PRTE_CAN_IFACE=udp://239.192.80.1:5481` |
   | BatteryManagement, ChargeControl | `PRTE_CAN_IFACE=udp://239.192.80.1:5482` |
   | RearDriveUnit, ParkingBrake | `PRTE_CAN_IFACE=udp://239.192.80.1:5483` |

6. 두 창의 터미널에서 망을 잇는다. 어느 쪽을 먼저 해도 된다. 먼저 실행한 쪽은 상대를 120 s 까지 기다린다.

   - PRTE vECU 창: `sh tools/zonal-wire.sh zones`
   - PARA vECU 창: `sh tools/zonal-wire.sh hpc`

7. 노드를 오른쪽 클릭하고 Run ECU 를 누른다. 먼저 PRTE vECU 창에서 Zone 셋과 엣지 ECU 일곱, 다음에 PARA vECU
   창에서 VehicleComputer 를 실행한다. CAN FD 버스는 `prte-canbus dump udp://239.192.80.1:5481` 처럼 본다.
   Zone 출력에는 HPC 가 보낸 명령 `[CMD ...]` 이, VehicleComputer 출력에는 Zone 의 응답과 상황 판단이 찍힌다.

8. PRTE vECU 창 터미널에서 `sh tools/zonal-wire.sh report` 를 실행한다. 서비스 인스턴스마다 Offer, 구독, 이벤트,
   메소드 호출 수가 나온다.

9. 끝나면 노드마다 오른쪽 클릭하고 Stop ECU 를 누른다.

## 통신 구조

```
PRTE vECU 컨테이너                                     PARA vECU 컨테이너

WestZone   192.168.30.11  tap0 --+
EastZone   192.168.30.12  tap1 --+-- prtebr0 -- vx0 == VXLAN == vx0   VehicleComputer  192.168.30.1
SouthZone  192.168.30.13  tap2 --+
```

- Zone 하나가 tap 하나를 쓴다. tap 셋은 브리지 prtebr0 에 붙는다.
- prtebr0 와 PARA vECU 컨테이너의 vx0 을 VXLAN 으로 잇는다 (VNI 4230, UDP 4789). 네 노드가 한 이더넷 망
  192.168.30.0/24 에 있다.
- SOME/IP-SD 는 멀티캐스트 224.244.224.245:30490 으로 오간다.
- `tools/zonal-wire.sh` 가 이 망을 만든다. 두 컨테이너는 작업 볼륨 하나를 함께 쓴다. 각 쪽은 자기 컨테이너 주소를
  `.paio/zonal-wire/` 에 적고 상대 주소를 읽는다.
- PARA 이미지에는 `ip` 명령이 없다. PARA 쪽 VXLAN 은 `tools/vxlan.py` 가 만든다.
- report 는 prtebr0 에서 tcpdump 로 받은 캡처를 센다.

```
WestZone   -- WestZoneCan  (udp://239.192.80.1:5481) -- FrontDriveUnit, PowerSteering, BrakeControl
EastZone   -- EastZoneCan  (udp://239.192.80.1:5482) -- BatteryManagement, ChargeControl
SouthZone  -- SouthZoneCan (udp://239.192.80.1:5483) -- RearDriveUnit, ParkingBrake
```

- Zone 마다 CAN FD 버스 하나: 중재 500 kbit/s, 데이터 2 Mbit/s, 8 바이트를 넘는 프레임은 CAN FD (BRS).
- 프레임, 신호, 주기는 SwRS_ZonalChassisEnergy 의 CAN FD Communication 장에 있다.
- Zone 의 PowerManager 가 시나리오 시각을 `<Zone>VehicleState` 프레임 (100 ms) 으로 보내고, 엣지 ECU 는 그 시각으로
  시나리오를 따른다.

## 노드

| 노드 | 플랫폼 | 주소 | vECU 에서 |
|---|---|---|---|
| VehicleComputer (Machine VehicleComputer) | AP (PARA) | 192.168.30.1 | PARA vECU 컨테이너의 vx0 |
| WestZone | CP (PRTE) | 192.168.30.11 | PRTE vECU 컨테이너의 tap0 |
| EastZone | CP (PRTE) | 192.168.30.12 | PRTE vECU 컨테이너의 tap1 |
| SouthZone | CP (PRTE) | 192.168.30.13 | PRTE vECU 컨테이너의 tap2 |
| FrontDriveUnit | CP (PRTE) | WestZoneCan | 앞 인버터와 모터 |
| PowerSteering | CP (PRTE) | WestZoneCan | 전동 조향 |
| BrakeControl | CP (PRTE) | WestZoneCan | 통합 제동, ABS / ESC / TCS, 휠 속도 |
| BatteryManagement | CP (PRTE) | EastZoneCan | 구동 배터리, 컨택터 |
| ChargeControl | CP (PRTE) | EastZoneCan | 충전구와 DC 충전 |
| RearDriveUnit | CP (PRTE) | SouthZoneCan | 뒤 인버터와 모터 |
| ParkingBrake | CP (PRTE) | SouthZoneCan | 전동 주차 브레이크 |

이더넷 클러스터 ZonalBackbone 하나 (192.168.30.0/24), SOME/IP-SD 는 224.244.224.245:30490 (UDP). 차량은
좌측 운전석 4도어 BEV 세단 (앞 트렁크 있음, 컨버터블 아님) 이고, West 는 좌측 (운전석 쪽), East 는 우측,
South 는 후방이다.

## 서비스

서비스 인터페이스 23 개, 인스턴스 33 개. 인스턴스 ID 는 Zone 번호 (West 1,
East 2, South 3). 각 서비스는:

- 상태 이벤트 `Status` (이벤트 그룹 `StatusGroup`): VSS 이름을 멤버로 갖는 구조체. Zone 은 값이 바뀌면 바로,
  바뀌지 않아도 200 ms 마다 보낸다.
- VSS actuator 마다 `Set` 메소드: 응답은 `CommandResult` (ACCEPTED, REJECTED, NOT_SUPPORTED,
  OUT_OF_RANGE). 요청은 목표값이고, 실제 값의 변화는 `Status` 로 나온다. Zone 안의 VSS 인스턴스 (문의
  Row1 / Row2, 빔의 Low / High 등) 는 첫 인자로 고른다.
- VSS attribute 는 getter 필드.

| 서비스 (ID) | VSS | 제공 Zone | 요소 |
|---|---|---|---|
| CabinDoor (0x4001) | Vehicle.Cabin.Door.Row1, Row2 | West (운전석 쪽), East (조수석 쪽) | Status, 메소드 10 |
| BodyMirror (0x4002) | Vehicle.Body.Mirrors | West, East | Status, 메소드 5 |
| BodyLights (0x4003) | Vehicle.Body.Lights | West, East, South | Status, 메소드 11 |
| BodyWindshield (0x4004) | Vehicle.Body.Windshield | East (Front), South (Rear) | Status, 메소드 7 |
| BodyTrunk (0x4005) | Vehicle.Body.Trunk | East (Front), South (Rear) | Status, 메소드 5 |
| BodyHood (0x4006) | Vehicle.Body.Hood | West | Status, 메소드 3 |
| BodyHorn (0x4007) | Vehicle.Body.Horn | West | Status, 메소드 1 |
| RainLightSensor (0x4008) | Vehicle.Body.Raindetection, Vehicle.Exterior.LightIntensity | East | Status |
| BodyRearMainSpoiler (0x4009) | Vehicle.Body.RearMainSpoilerPosition | South | Status, 메소드 1 |
| CabinLight (0x400A) | Vehicle.Cabin.Light | West, East | Status, 메소드 12 |
| CabinSunroof (0x400B) | Vehicle.Cabin.Sunroof | East | Status, 메소드 4 |
| CabinRearShade (0x400C) | Vehicle.Cabin.RearShade | South | Status, 메소드 3 |
| CabinRearviewMirror (0x400D) | Vehicle.Cabin.RearviewMirror | East | Status, 메소드 1 |
| CabinConvertible (0x400E) | Vehicle.Cabin.Convertible | South | Status |
| CabinWindowChildLock (0x400F) | Vehicle.Cabin.IsWindowChildLockEngaged | West | Status, 메소드 1 |
| VehicleBodyConfiguration (0x4010) | Body.BodyType, Cabin.DoorCount, DriverPosition, SeatRowCount, SeatPosCount | West | getter 5 |
| ZonePowerOptimize (0x4011) | Body 와 Cabin 의 PowerOptimizeLevel, IsAutoPowerOptimize | West, East, South | Status, 메소드 2 |
| DriveMotor (0x4012) | Vehicle.Powertrain.ElectricMotor, CAAM VCS_MotCtrl | West (앞), South (뒤) | Status, 메소드 2 (SetTorque, SetMode), 필드 3 |
| TractionBattery (0x4013) | Vehicle.Powertrain.TractionBattery, CAAM EMS_PowerSupplier | East | Status, 메소드 1 (SetHighVoltage), 필드 3 |
| BatteryCharging (0x4014) | Vehicle.Powertrain.TractionBattery.Charging, CAAM EMS_ChargingIndicator | East | Status, 메소드 4 |
| SteeringSystem (0x4015) | Vehicle.Chassis.SteeringWheel, CAAM VCS_SteerWhl | West | Status, 메소드 1 (SetOverlayTorque) |
| BrakeSystem (0x4016) | Vehicle.Speed, Vehicle.Chassis.Brake, Axle, Vehicle.ADAS.ABS / ESC / TCS | West | Status, 메소드 3 |
| ParkingBrake (0x4017) | Vehicle.Chassis.ParkingBrake, CAAM VCS_EPB | South | Status, 메소드 2 |

## Zone (CP)

Zone 마다 SW-C 하나 (WestZoneBcm, EastZoneBcm, SouthZoneBcm) 가 그 Zone 의 서비스를 모두 제공한다. 실행
단위는 초기화, 10 ms 시뮬레이션 (모터 이동, 램프 점멸, 시나리오 입력), 200 ms 상태 송신, 오퍼레이션마다 서버
runnable 이다. 개발자 코드는 `code/<Zone>/src` 와 `code/<Zone>/include` 에 있다 (생성기가 쓰지 않는 파일).
BSW 구성은 PRTE Platform Import 와 PRTE AUTO CONFIGURATION 으로 만들었다.

차량 서비스 인스턴스마다 Zone SW-C 하나 (예 WestZoneDriveMotor, EastZoneTractionBattery) 가 게이트웨이다. 엣지 ECU 의
상태 프레임을 읽어 Status 를 내고 (CAN 의 원시값을 VSS 형으로), 명령은 결과로 답하고 명령 프레임을 10 ms 마다
보낸다. CAN 신호의 범위를 넘는 명령은 OUT_OF_RANGE.

## 엣지 ECU (CP)

| ECU | SW-C (기능별) |
|---|---|
| FrontDriveUnit | FrontInverterControl (모터 모드, 토크 추종, 속도), FrontMotorMonitor (모터와 냉각수 열 모델, 토크 한계) |
| PowerSteering | SteeringAngleSensing (조향각, 각속도), SteeringAssistControl (어시스트, 오버레이 토크) |
| BrakeControl | WheelSpeedSensing (휠 속도, 차속), BrakeActuation (페달, 마스터 실린더 압력), StabilityControl (ABS / ESC / TCS) |
| BatteryManagement | CellMonitor (셀 전압과 온도), StateEstimator (SOC, SOH, 전류, 출력 한계), ContactorControl (프리차지, 컨택터) |
| ChargeControl | ChargePortControl (덮개, 케이블 잠금), ChargeSessionControl (DC 충전 세션) |
| RearDriveUnit | RearInverterControl, RearMotorMonitor |
| ParkingBrake | ParkingBrakeControl (캘리퍼 작동, 자동 체결) |

엣지 ECU 의 개발자 코드도 `code/<ECU>/src` 와 `code/<ECU>/include` 에 있다. 차량 물리 (도로, 운전자의 페달, 젖은 노면,
충전기) 는 엣지 ECU 가 시나리오 시각으로 모사한다.

## HPC (AP)

| AA | 하는 일 |
|---|---|
| BodyStateMonitor | Zone 서비스 전부를 구독해 차체 상태를 모으고, 차량 속성 (VehicleBodyConfiguration) 을 읽고, 상황이 바뀔 때마다와 10 s 마다 로그한다 |
| AccessController | Zone 셋의 ZonePowerOptimize 를 이어받아 시나리오를 시작하고, 디지털 키로 60 s 에 잠그고 95 s 에 연다 (잠글 때 창과 선루프 닫기, 미러 접기), 창 잠금 중 뒷좌석 창 스위치로 움직이는 창을 멈추고, 잠근 지 10 s 뒤 Zone 의 전원 최적화를 레벨 8, 열 때 0 으로 한다 |
| LightingController | 라이트 스위치를 따른 외부 조명 (AUTO 는 조도와 비), 연 뒤 10 s 웰컴 라이트, 문이 열린 동안과 닫힌 뒤 10 s 실내등 |
| VisibilityController | 앞 와이퍼 (RAIN_SENSOR 는 비 세기로 빈도, 마른 동안 STOP_HOLD), 앞 와이퍼가 40 회/분 이상일 때 뒤 와이퍼, 비 오는 동안 미러 열선 |
| SecurityMonitor | 문과 트렁크가 모두 잠기고 2 s 뒤 경계, 경계 중 문, 트렁크, 후드가 열리면 10 s 동안 경적 펄스와 비상등 |
| ModeController | 기동 뒤 SM 에 RequestTransition(1001) 을 보내 UserFG 를 On 으로 한다 (다른 AA 는 UserFG 가 On 일 때 실행된다) |
| VehicleMotionController | 고전압이 ON 이 되고 1.5 s 뒤 (충전 케이블이 없으면) 구동 유닛을 TORQUE_CONTROL 로, 주차 브레이크를 푼다. 차속에서 구동력을 계산해 토크를 앞 40 %, 뒤 60 % 로 나누고, 제동 페달은 회생 (1 % 당 4 Nm), TCS 중 뒤 토크 절반, 순항 5 s 뒤 차선 유지 오버레이 1.5 Nm 3 s, 정차 1 s 뒤 HV_STANDBY 와 주차 브레이크 |
| EnergyManager | 운전석 문이 닫히고 1 s 뒤 고전압 ON, 주차 1 s 뒤 OFF, 그 5 s 뒤 충전구 덮개 열기, 케이블이 꽂히면 잠금, 충전 한계 80 %, 고전압 ON, 충전 시작, CHARGE_END 에서 멈추고 고전압 OFF, 잠금 해제 1 s 뒤 케이블 잠금 해제, 뽑힌 1 s 뒤 덮개 닫기 |

응용은 Zone 인스턴스마다 마지막으로 받은 Status 로 판단한다. 1 s 동안 Status 가 오지 않은 인스턴스에는 명령을
보내지 않는다. 판단은 그 인스턴스의 마지막 Status 로 계속한다. 문 상태가 끊겨도 로우빔은 라이트 스위치를 따른다.

HPC 의 사용자 코드와 그 적용 방법은 `solution/README.md` 에 있다.

## 시나리오 (120 s 마다 반복)

| 시각 | 노드 | 일 |
|---|---|---|
| 5 s, 9 s | WestZone | 운전석 문이 열리고 닫힌다 (실내등이 켜지고, 닫힌 지 10 s 뒤 꺼진다) |
| 12 s | WestZone | 라이트 스위치 AUTO |
| 14 s | VehicleComputer | 운전석 문이 닫힌 것을 받고 1 s 뒤 EnergyManager 가 고전압을 켠다 |
| 15 s | EastZone | 와이퍼 스위치 RAIN_SENSOR |
| 16 s | VehicleComputer | 고전압이 켜지고 1.5 s 뒤 구동 유닛 TORQUE_CONTROL, 주차 브레이크 해제 |
| 17 s ~ 30 s | BrakeControl | 출발: 차속이 0 에서 60 km/h 로, 그 뒤 60 km/h 유지 |
| 20 s ~ 30 s | EastZone | 비가 0 에서 70 % 로 (와이퍼 20, 40, 60 회/분, 뒤 와이퍼, 미러 열선, 50 % 부터 로우빔) |
| 25 s ~ 35 s | EastZone | 해 질 녘: 외부 조도 80 % 에서 10 % 로 |
| 28 s ~ 31 s | BrakeControl | 젖은 노면에서 뒷바퀴가 12 % 미끄러진다 (TCS, 뒤 토크 절반) |
| 35 s ~ 38 s | VehicleComputer | 차선 이탈: 왼쪽 오버레이 토크 1.5 Nm |
| 40 s ~ 50 s | WestZone | 창 잠금 (45 s 에 EastZone 의 뒷좌석 오른쪽 창 스위치를 HPC 가 멈춘다) |
| 45 s ~ 55 s | BrakeControl | 제동 페달 30 % (회생), 55 s 에 정차 |
| 55 s ~ 65 s | EastZone | 비가 그친다 (와이퍼 STOP_HOLD, 미러 열선 꺼짐) |
| 56 s, 57 s | VehicleComputer | 정차: 구동 유닛 HV_STANDBY 와 주차 브레이크, 이어 고전압 OFF |
| 60 s | VehicleComputer | 디지털 키 잠금 (2 s 뒤 경계) |
| 62 s | VehicleComputer | 충전 요청: EnergyManager 가 충전구 덮개를 연다 |
| 64 s | ChargeControl | DC 충전기 케이블이 꽂힌다 (케이블 잠금, 한계 80 %, 고전압 ON, 충전 시작) |
| 70 s | VehicleComputer | Zone 셋의 전원 최적화 레벨 8 |
| 80 s, 85 s | SouthZone | 경계 중 뒤 트렁크가 강제로 열리고 (경보 10 s) 닫힌다 |
| 95 s | VehicleComputer | 디지털 키 해제 (경보 해제, 웰컴 라이트, 전원 최적화 0) |
| 96 s | VehicleComputer | 운전자 복귀: EnergyManager 가 충전 케이블 잠금을 푼다 |
| 100 s | ChargeControl | 충전 케이블을 뽑는다 (1 s 뒤 덮개 닫힘) |
| 105 s ~ 110 s | EastZone | 날이 밝는다 (AUTO 로우빔 꺼짐) |
| 112 s, 115 s | WestZone | 라이트 스위치 OFF, 운전석 문 열림 (118 s 에 닫힘) |

## 요구사항

`requirement/` 에 있다.

| 문서 | 내용 |
|---|---|
| SyRS_ZonalBody | 시스템 요구사항 30 개 |
| SwRS_ZonalBody | 소프트웨어 요구사항 97 개 (서비스 인터페이스마다 사양 장 하나), SyRS 로의 derived-from 241 개 |
| SyRS_ZonalChassisEnergy | 에너지, 구동, 섀시 시스템 요구사항 13 개 (배치의 근거는 ce.edges) |
| SwRS_ZonalChassisEnergy | 소프트웨어 요구사항 17 개 (CAN FD Communication 장 포함), SyRS 로의 derived-from 39 개 |
| Architecture_ArchitectureElements | 설계 요소 66 개, 요구사항의 allocated-to 571 개 |
| Model/ZonalChassisEnergy | SysML v2 모델 (부품, 포트, 인터페이스, 상태 기계, 메시지), 뷰 6 개 |

## 현재 상태 (2026-12-07)

- 설계와 코드는 PAIO 빌더로 만들고 PAIO 앱에서 열어 다시 저장했다 (System, VFB 캔버스 Auto Layout). 앱에서 노드 열하나를
  코드 생성했고 오류 0 개였다. 생성 파일은 빌더의 것과 같다 (생성 시각만 다름).
- `code/` 의 노드 열하나를 PAIO 밖 리눅스 (WSL) 의 PRTE, PARA SDK 로 빌드하고, 위 직접 실행과 같은
  망 (CAN FD 는 UDP 멀티캐스트, 이더넷은 브리지와 tap) 으로 함께 돌려 시나리오를 확인했다: 14 s 고전압 ON, 16 s
  TORQUE_CONTROL 과 주차 브레이크 해제, 17 s ~ 30 s 0 에서 60 km/h, 28 s TCS, 37 s 차선 유지, 48 s ~ 57 s 회생, 58 s
  HV_STANDBY 와 주차 브레이크, 59 s 고전압 OFF, 67 s 덮개 열림, 69 s 케이블 잠금과 충전 시작, 72 s FAST_CHARGING, 90 s
  CHARGE_END, 104 s 케이블 잠금 해제, 109 s 덮개 닫힘. 실제 시각은 위 시나리오 표보다 HPC 판단만큼 늦다.
- 위 두 사용 방법을 PAIO 앱의 vECU 컨테이너에서 돌렸다 (PRTE `PRTE_vECU_26.12.06_x64`, PARA `26.12.04-local`).
  - Network Simulation: 노드 열하나가 vECU 로 붙어 156 s 돌았다. CAN FD 버스 셋의 오류 프레임은 0 이고, STATISTICS 의
    모든 프레임이 설계 주기의 10 % 안이다. SEQUENCE 에 SOME/IP Offer, 구독, 통지가 오가고, CAN FD 프레임은 TRACE 의
    CAN 탭에서 본다. 시나리오: 14.1 s 고전압 ON, 16.3 s TORQUE_CONTROL, 17.1 s 출발, 28.3 s TCS, 35.1 s 차선 유지,
    56.2 s HV_STANDBY, 63.0 s 덮개 열림, 64.6 s 케이블 잠금, 67.3 s FAST_CHARGING, 84.7 s CHARGE_END, 96.1 s 케이블
    잠금 해제, 101.4 s 덮개 닫힘. 실행을 시작한 뒤 처음 8 s 쯤은 프로그램 열하나가 함께 뜨는 동안이라 CHECKS 에 수신
    시간 초과와 주기 경고가 남는다.
  - CP 노드 열의 `gen/` 을 PRTE 26.12.07 릴리스 (태그 R2511-v261207) 생성기 26.12.7 로 다시 만든 뒤 (26.12.6 과 생성 코드는
    같고 `generated-files.json` 의 생성기 버전과 빌드만 다르다), Network Simulation 을 PRTE
    `pars.popcornsar.com/prte/vecu:PRTE_vECU_26.12.07_x64` 와 PARA `26.12.04-local` 로 다시 돌렸다 (2026-12-08). 노드 열하나가
    빌드되고 vECU 로 붙어 150 s 돌았고, 시나리오: 14.1 s 고전압 ON, 16.2 s TORQUE_CONTROL, 17.1 s 출발, 28.2 s TCS, 35.3 s
    차선 유지, 56.3 s HV_STANDBY, 63.2 s 덮개 열림, 64.7 s 케이블 잠금, 67.3 s FAST_CHARGING, 84.9 s CHARGE_END, 96.1 s
    케이블 잠금 해제, 101.5 s 덮개 닫힘. 두 vECU 창에서 직접 실행은 이 이미지로 다시 돌리지 않았다.
  - PARA 를 릴리스 이미지 `PARA_vECU_26.12.08_x64` (SDK R25-11_v26.12.08) 로 바꿔 두 사용 방법을 다시 돌렸다 (2026-12-08,
    PRTE `PRTE_vECU_26.12.07_x64`). Network Simulation: 노드 열하나가 빌드되고 vECU 로 붙어 150 s 돌았고, 시나리오: 14.1 s
    고전압 ON, 16.3 s TORQUE_CONTROL, 17.1 s 출발, 28.3 s TCS, 35.0 s 차선 유지, 56.1 s HV_STANDBY, 62.9 s 덮개 열림, 64.4 s
    케이블 잠금, 67.1 s FAST_CHARGING, 84.5 s CHARGE_END, 96.2 s 케이블 잠금 해제, 101.2 s 덮개 닫힘. 두 vECU 창에서 직접
    실행: 시나리오가 14.0 s 에서 101.3 s 사이에 같은 순서로 나왔고, `zonal-wire.sh report` 의 서비스 인스턴스 33 개 모두
    Offer, 구독, ACK 가 나왔다 (Nack 0).
  - 두 vECU 창에서 직접 실행: 시나리오가 위 시나리오 표에서 0.8 s 안에 나왔고 (14.1 s 에서 101.3 s), `zonal-wire.sh
    report` 에 서비스 인스턴스마다 Offer, 구독, ACK 가 나왔다. South CAN FD 버스의 10 ms 프레임은 10.00 ms 간격이다.
