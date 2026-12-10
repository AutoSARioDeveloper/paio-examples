# CAN — Classic Platform CAN 예제

ECU 두 개 (SENDER, RECEIVER) 가 CAN 버스 하나 (500 kbit/s) 로 명령과 상태를 주고받는 예제다. PAIO 로 설계하고 PRTE 로
코드를 생성했으며, PRTE vECU 에서 두 ECU 의 빌드와 실행을 확인했다.

```
SENDER (SwcSender) ── FrmSenderCommand  0x100 ──> RECEIVER (SwcReceiver)
SENDER (SwcSender) <── FrmReceiverStatus 0x200 ── RECEIVER (SwcReceiver)
```

| 프레임 | ID | 주기 | 보냄 → 받음 | 시그널 |
|---|---|---|---|---|
| FrmSenderCommand | 0x100 | 100 ms | SENDER → RECEIVER | CmdSetpoint (uint16, 0.01), CmdAlive (uint8) |
| FrmReceiverStatus | 0x200 | 100 ms | RECEIVER → SENDER | StsActual (uint16, 0.01), StsAlive (uint8) |

| SW-C | 하는 일 |
|---|---|
| SwcSender (SENDER) | 설정값을 20.00, 50.00, 35.00, 65.00 순서로 5 초마다 바꿔 보내고, RECEIVER 의 실제값이 설정값에 닿으면 알린다 |
| SwcReceiver (RECEIVER) | 받은 설정값 쪽으로 실제값을 100 ms 마다 1.00 씩 옮겨 보낸다 |
