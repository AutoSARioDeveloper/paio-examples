# solution — 실습 정답 코드 (재생성에도 남는 사용자 코드)

PARA 코드 생성(Code Generation > PARA)은 `code/<Machine>/` 아래 파일을 매번 다시 쓴다. AA 소스
(`{Process}/src/**`)도 생성기 소유라서, 그 안에 쓴 사용자 코드는 재생성 때 덮어써진다. 이 폴더가 그
사용자 코드를 보관하고, 재생성 뒤에 다시 넣는다.

## 구성

| 경로 | 내용 |
|---|---|
| `HPC/<path>` | 사용자가 고친 생성 파일과 새로 만든 파일. `<path>` 는 `code/HPC/` 아래 경로와 같다 |
| `.generated/HPC/<path>` | 고친 생성 파일 각각의, 고치기 전 생성본(기준본) |
| `apply-user-code.sh` | 적용·확인·저장 스크립트 (POSIX sh, vECU 컨테이너 터미널에서 실행) |

이 데모의 사용자 코드:

| AA | 파일 | 하는 일 |
|---|---|---|
| Sensor | `include/sensor/aa/app/virtual_sensor.h` (새 파일), `src/sensor/aa/sensor.cpp`, `src/sensor/aa/port/sensor.cpp` | 100 ms 주기로 사인파(진폭 10, 주기 10 s)를 SensorData 이벤트로 발행(송신할 때마다 `Send SensorData = 값` 로그), Calibrate 는 value * factor + offset 을 돌려줌. ara::per(KVS `SensorKvs`, 포트 `PerKvs`): 기동마다 `BootCount` +1, `SampleIndex` 를 1 초마다 저장하고 다음 기동 때 그 샘플부터 사인파를 이어감 |
| Fusion | `include/fusion/aa/app/moving_average.h` (새 파일), `src/fusion/aa/fusion.cpp` | 받은 값의 이동평균(최근 10개)을 10개마다 로그, 첫 샘플 뒤 Calibrate(2.0, 1.0) 1회 호출. ara::per(File Storage `FusionFs`, 포트 `AverageLog`): 10개마다 `samples,average` 한 줄을 `average.csv` 에 덧붙이고, 기동 때 이전 실행의 행 수를 로그 |
| Actuator | `include/actuator/aa/app/threshold_switch.h` (새 파일), `src/actuator/aa/actuator.cpp` | 임계값 이상이면 ON, 미만이면 OFF, 바뀔 때마다 로그. ara::per(KVS `ActuatorKvs`, 포트 `PerKvs`): 임계값을 키 `Threshold`(초기값 5.0)에서 읽고, 전환 횟수 `SwitchCount` 를 저장해 다음 기동 때 이어 셈 |
| ModeController | `include/modecontroller/aa/app/mode_request.h` (새 파일), `src/modecontroller/aa/modecontroller.cpp` | 기동 후 RequestTransition(1001) 로 SM Controller 를 Off -> On 으로 전환 요청, CurrentState 를 그 값과 Controller 상태로 로그 (SM 모듈의 NOTIFICATIONS 가 준 값: Off 0, On 1; 요청이 받아들여진 뒤 `ModeController::CurrentState = 1 (On)`) |

생성 파일에는 `put your code` 자리(Initialize)와 `Run()` 의 워커 목록에만 코드를 넣었고, 로직은 새 헤더
(`app/`)에 두었다. 새 헤더는 생성기가 쓰지 않는 파일이라 재생성에도 지워지지 않는다.

ara::per 포트가 있는 AA 의 `Run()` 에는 생성기가 예제 `RunPersistencyExample()` 호출을 넣는다. 예제는
모든 키(파일)를 고정 값으로 다시 쓰므로, 저장 값이 실행마다 이어지도록 그 호출은 주석으로 막았다.

ara::per 설계 메모 (PARA vECU 26.10.30 에서 측정):

- KVS 키와 파일의 UPDATE STRATEGY 는 OVERWRITE 로 둔다. KEEP-EXISTING 이면 PARA 런타임이 그 키의
  `SetValue` 를 `IllegalWriteAccess` 로 거부한다(저장소 단위는 KEEP-EXISTING 그대로).
- persistency 포트 이름을 `Storage` 로 하지 않는다. 생성된 포트 클래스의 접근 메서드 `Storage()` 와
  이름이 겹쳐 컴파일되지 않는다.
- 저장 위치: 설치 폴더의 `var/persistency/kvs/<저장소>/`, `var/persistency/fs/<저장소>/`
  (`code/HPC/build/install/` 아래). 이 폴더를 지우면 초기값부터 다시 시작한다.

## 사용법 (vECU 컨테이너 터미널, 프로젝트 폴더에서)

```sh
sh solution/apply-user-code.sh          # 재생성 뒤: 사용자 코드를 code/ 에 넣는다
sh solution/apply-user-code.sh check    # 넣지 않고 무엇을 할지만 본다
sh solution/apply-user-code.sh save     # code/ 에서 고친 파일을 solution/ 로 되돌려 저장한다
sh solution/apply-user-code.sh track HPC/Fusion/src/main.cpp   # 새로 고칠 생성 파일을 등록(고치기 전에)
```

`apply` 는 생성기가 그 파일을 고치기 전과 같은 내용으로 다시 썼을 때만 덮어쓴다(`GENERATED DATE` 줄은
비교하지 않는다). 설계를 바꿔 생성 결과가 달라졌으면 아무것도 복사하지 않고 그 파일을 `CONFLICT` 로
알려 준다. 그때는 `.generated/HPC/<path>`(기준본), `HPC/<path>`(내 코드), `code/HPC/<path>`(새 생성본)을
비교해 손으로 합친 뒤 `track` 과 `save` 로 다시 등록한다.

## 실행 순서

1. PAIO 에서 Code Generation > PARA → HPC → Generate
2. vECU 뷰의 PARA vECU 카드 → OPEN (컨테이너 창이 열린다)
3. 컨테이너 창 터미널: `sh solution/apply-user-code.sh`
4. Explorer 의 `code/HPC` 우클릭 → Build ECU → Run ECU
5. ECU RUNS 출력에서 ModeController 의 `RequestTransition( 1001 ) accepted` 뒤에 Sensor, Fusion,
   Actuator 가 시작하는 것(이 셋은 UserFG/On 에서만 실행된다)과 각자의 로그를 확인한다. Functional
   Cluster(EM, CM, SM 등)는 설계의 LOG CONFIG(ERROR)대로 오류만 출력한다. 플랫폼 로그까지 보려면
   ECU Settings 의 실행 환경에 `PARA_LOG_LEVEL=info` 를 넣는다
6. Stop ECU 뒤 Run ECU 를 다시 하면 `Sensor::BootCount = 2`, `Sensor::SampleIndex restored = …`,
   `Actuator::… SwitchCount restored = …`, `Fusion::average.csv holds … rows from earlier runs` 로
   ara::per 에 저장한 값이 이어지는 것을 확인한다
