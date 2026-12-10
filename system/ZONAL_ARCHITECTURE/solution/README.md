# solution — HPC 사용자 코드 (재생성에도 남는 코드)

PARA 코드 생성 (Code Generation > PARA) 은 `code/VehicleComputer/` 아래 파일을 매번 다시 쓴다. AA 소스
(`{Process}/src/**`) 도 생성기 소유라서, 그 안에 쓴 사용자 코드는 재생성 때 덮어써진다. 이 폴더가 그 사용자
코드를 보관하고, 재생성 뒤에 다시 넣는다. (Zone 의 코드 `code/<Zone>/src`, `code/<Zone>/include` 는 PRTE 가 쓰지
않는 파일이라 여기에 두지 않는다.)

## 구성

| 경로 | 내용 |
|---|---|
| `VehicleComputer/<path>` | 사용자가 고친 생성 파일과 새로 만든 파일. `<path>` 는 `code/VehicleComputer/` 아래 경로와 같다 |
| `.generated/VehicleComputer/<path>` | 고친 생성 파일 각각의, 고치기 전 생성본 (기준본) |
| `apply-user-code.sh` | 적용, 확인, 저장 스크립트 (POSIX sh, vECU 컨테이너 터미널에서 실행) |

이 예제의 사용자 코드:

| AA | 파일 | 하는 일 |
|---|---|---|
| BodyStateMonitor | `include/bodystatemonitor/aa/app/situation_logic.h`, `zonal_app.h` (새 파일), `src/bodystatemonitor/aa/bodystatemonitor.cpp` | Zone 서비스 26 인스턴스를 모두 구독해 문, 트렁크, 후드, 창, 선루프, 잠금, 조명, 비와 조도, 와이퍼, 경적, Zone 마다 전원 최적화 레벨을 모으고, 바뀔 때마다 한 줄과 10 s 마다 요약을 로그한다. West Zone 이 보이면 VehicleBodyConfiguration 의 속성 다섯을 읽는다 |
| AccessController | `include/accesscontroller/aa/app/access_logic.h`, `zonal_app.h` (새 파일), `src/accesscontroller/aa/accesscontroller.cpp` | Zone 셋의 ZonePowerOptimize 가 보이면 그 전원 최적화를 이어받아 모든 노드의 시나리오를 시작한다. 120 s 마다 60 s 에 잠그고 95 s 에 연다. 창 잠금 중 자기 스위치로 움직이는 뒷좌석 창을 스위치를 누를 때마다 한 번 멈춘다. 잠근 지 10 s 뒤 Zone 셋의 전원 최적화를 레벨 8, 열 때 0 으로 한다 |
| LightingController | `include/lightingcontroller/aa/app/lighting_logic.h`, `zonal_app.h` (새 파일), `src/lightingcontroller/aa/lightingcontroller.cpp` | 외부 조명은 West Zone 의 라이트 스위치를 따르고, AUTO 에서는 East Zone 센서의 조도와 비를 따른다. 연 뒤 10 s 동안 차폭등과 앰비언트 조명 (웰컴 라이트). 실내등은 문이 열린 동안과 마지막 문이 닫힌 뒤 10 s 켜고, 잠그면 바로 끈다 |
| VisibilityController | `include/visibilitycontroller/aa/app/visibility_logic.h`, `zonal_app.h` (새 파일), `src/visibilitycontroller/aa/visibilitycontroller.cpp` | 앞 와이퍼는 East Zone 의 와이퍼 스위치를 따르고, RAIN_SENSOR 에서는 비 세기로 빈도를 고르고 마른 동안 STOP_HOLD. 앞 와이퍼가 40 회/분 이상이면 South Zone 의 뒤 와이퍼를 켠다. 비가 오는 동안 두 미러의 열선을 켠다 |
| SecurityMonitor | `include/securitymonitor/aa/app/alarm_logic.h`, `zonal_app.h` (새 파일), `src/securitymonitor/aa/securitymonitor.cpp` | 문과 두 트렁크가 모두 IsLocked 를 알리면 2 s 뒤 경계, 하나라도 풀리면 해제. 경계 중 문, 트렁크, 후드가 열리면 10 s 동안 (또는 해제까지) 경적을 500 ms 펄스로 울리고 Zone 셋의 비상등을 켠다 |
| VehicleMotionController | `include/vehiclemotioncontroller/aa/app/motion_logic.h`, `zonal_app.h` (새 파일), `src/vehiclemotioncontroller/aa/vehiclemotioncontroller.cpp` | 고전압이 ON 이 되고 1.5 s 뒤 충전 케이블이 꽂혀 있지 않으면 앞뒤 구동 유닛을 TORQUE_CONTROL 로 하고 주차 브레이크를 푼다. Brake System 이 잰 차속으로 가속과 주행 저항의 힘을 계산해 토크를 앞 40 %, 뒤 60 % 로 나누고 (제동 페달 1 % 당 회생 4 Nm), 배터리의 출력 한계와 구동 유닛이 알린 토크 한계 안에 둔다. TCS 가 걸리면 뒤 토크를 절반으로. 59 km/h 이상 순항 5 s 뒤 차선 유지 오버레이 1.5 Nm 를 3 s. 정차 1 s 뒤 HV_STANDBY 와 주차 브레이크 |
| EnergyManager | `include/energymanager/aa/app/energy_logic.h`, `zonal_app.h` (새 파일), `src/energymanager/aa/energymanager.cpp` | 운전석 문이 닫히고 1 s 뒤 고전압 ON, 구동 유닛이 TORQUE_CONTROL 에서 나오고 1 s 뒤 OFF, 그 5 s 뒤 충전구 덮개를 연다. 케이블이 꽂히면 잠그고 충전 한계 80 %, 고전압 ON, ON 이 되면 충전 시작. CHARGE_END 에서 충전을 멈추고 고전압 OFF. 잠금이 풀리고 1 s 뒤 케이블 잠금을 풀고, 뽑히고 1 s 뒤 덮개를 닫는다. 배터리 속성을 한 번 읽고 고전압 상태와 충전 표시가 바뀔 때마다, 배터리는 5 s 마다 로그한다 |
| ModeController | `include/modecontroller/aa/app/mode_request.h` (새 파일), `src/modecontroller/aa/modecontroller.cpp` | 기동 뒤 RequestTransition(1001) 로 SM Controller 를 Off 에서 On 으로 요청한다 (ActionList_On 이 UserFG 를 On 으로 하고 다섯 BCM AA 가 시작한다), CurrentState 를 그 값과 Controller 상태로 로그한다 (SM 모듈의 NOTIFICATIONS 가 준 값: Off 0, On 1; 요청이 받아들여진 뒤 `CurrentState = 1 (On)`) |

다섯 BCM AA 와 VehicleMotionController, EnergyManager 는 같은 `zonal_app.h` 를 하나씩 갖는다 (AA 마다 CMake 프로젝트와 include 폴더가 따로라서). 이 파일이
Zone 인스턴스 (요구 포트 하나: 마지막 Status, 받은 적이 있는지, 가용 여부), 명령 (가용한 인스턴스에만 보내고 Zone 의
응답과 함께 로그), 출력 (결정이 바뀔 때만 보내는 값), 로그 컨텍스트 `APP` 를 정한다. 판단마다 그 판단에 필요한
인스턴스의 첫 Status 를 기다리고, 그 뒤에는 가장 최근 Status 를 쓴다 (가용하지 않은 인스턴스는 마지막으로 받은 것).
그래서 한 인스턴스가 끊겨도 그 인스턴스가 필요 없는 판단은 이어진다. 생성 파일에는 Initialize 의 사용자 코드
자리와 `Run()` 의 워커 목록에만 코드를 넣었고, 로직은 새 헤더 (`app/`) 에 두었다. 새 헤더는 생성기가 쓰지 않는
파일이라 재생성에도 지워지지 않는다.

## 사용법 (vECU 컨테이너 터미널, 프로젝트 폴더에서)

```sh
sh solution/apply-user-code.sh          # 재생성 뒤: 사용자 코드를 code/ 에 넣는다
sh solution/apply-user-code.sh check    # 넣지 않고 무엇을 할지만 본다
sh solution/apply-user-code.sh save     # code/ 에서 고친 파일을 solution/ 로 되돌려 저장한다
sh solution/apply-user-code.sh track VehicleComputer/AccessController/src/main.cpp   # 새로 고칠 생성 파일을 등록 (고치기 전에)
```

`apply` 는 생성기가 그 파일을 고치기 전과 같은 내용으로 다시 썼을 때만 덮어쓴다 (`GENERATED DATE` 줄은 비교하지
않는다). 설계를 바꿔 생성 결과가 달라졌으면 아무것도 복사하지 않고 그 파일을 `CONFLICT` 로 알려 준다. 그때는
`.generated/VehicleComputer/<path>` (기준본), `VehicleComputer/<path>` (내 코드), `code/VehicleComputer/<path>`
(새 생성본) 를 비교해 손으로 합친 뒤 `track` 과 `save` 로 다시 등록한다.

## 실행 순서

1. PAIO 에서 Code Generation > PARA, VehicleComputer, Generate
2. vECU 뷰의 PARA vECU 카드, OPEN (컨테이너 창이 열린다)
3. 컨테이너 창 터미널: `sh solution/apply-user-code.sh`
4. 이더넷 연결: `sh tools/zonal-wire.sh hpc` (PRTE vECU 쪽 `zones` 와 함께, 프로젝트 `README.md`)
5. Explorer 의 `code/VehicleComputer` 우클릭, Build ECU, Run ECU
6. ECU RUNS 출력에서 ModeController 의 `RequestTransition(1001) accepted` 뒤에 다섯 BCM AA 가 시작하는 것과,
   Zone 이 실행 중이면 각 AA 의 `APP` 로그 (구독한 인스턴스, 보낸 명령과 Zone 의 응답, 상황) 를 확인한다
