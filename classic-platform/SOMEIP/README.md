# SOMEIP — Classic Platform SOME/IP 예제

ECU 두 개 (PROVIDER, CONSUMER) 가 이더넷 위에서 SOME/IP 로 서비스를 주고받는 예제다. PROVIDER 가 서비스 두 개를
제공하고 CONSUMER 가 둘 다 쓴다. PAIO 로 설계하고 PRTE 로 코드를 생성했으며, PRTE vECU 에서 두 ECU 의 빌드와 실행을
확인했다.

```
PROVIDER  192.168.20.11 ──┐
                          ├── 이더넷
CONSUMER  192.168.20.12 ──┘
```

| 서비스 (ID) | 제공 → 사용 | 요소 |
|---|---|---|
| SvcTelemetry (0x1234) | PROVIDER → CONSUMER | 필드 ev 의 notifier (100 ms 마다), 이벤트 tpMsg (3000 바이트 배열, 1 s 마다, SOME/IP-TP) |
| SvcCalc (0x1235) | PROVIDER → CONSUMER | 메소드 Calc (a + b 를 돌려줌), 메소드 ping (응답 없음) |

| SW-C | 하는 일 |
|---|---|
| SwcProvider (PROVIDER) | ev 와 tpMsg 를 보내고, Calc 에 a + b 로 답하고, ping 을 받는다 |
| SwcConsumer (CONSUMER) | ev 와 tpMsg 를 받아 3000 바이트가 온전한지 보고, 1 초마다 Calc 를 불러 합을 확인하며, ping 을 한 번 부른다 |
