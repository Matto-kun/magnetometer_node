# Magnetometer node tasks and control

The node has two application tasks. Flags select suspend or measure. The TCP task sends CBOR frames and can stop the radio.

Open this file in VS Code. A Mermaid preview draws the figures.

Evidence comes from `src/main.cpp`, `src/app_mag.cpp`, `src/app_wifi.cpp`, `src/app_sd_log.cpp`, and `include/config.hpp`. The source has no state enum.

## Contents

- [Symbol index](#symbol-index)
- [Main task interaction](#main-task-interaction)
- [Task overview](#task-overview)
- [Sample control](#sample-control)
- [TCP control](#tcp-control)
- [Task inventory](#task-inventory)
- [Variables and IPC by task](#variables-and-ipc-by-task)
- [State inventory](#state-inventory)
- [Variables by state](#variables-by-state)
- [Open points](#open-points)

## Symbol index

The first table lists the application tasks. The later tables list queues, flags, commands, and constants. The access tables in this file list who reads and who writes each symbol.

`s_mag` and `s_fft` exist in two files. The index gives both meanings.

| Task | Entry | Meaning |
|------|-------|---------|
| `app_main` | `app_main` | IDF main task. It mounts the card, starts `mag_sample`, then starts the SoftAP. A good start returns. A Wi-Fi start failure stays in `park`. |
| `mag_sample` | `sampleTask` | Sample task on `kCoreLog`. Priority 6. Stack 12288. It reads the QMC5883P, writes the card, and applies commands. |
| `mag_tcp` | `tcpTask` | TCP task on `kCoreWifi`. Priority 5. Stack 8192. It accepts one client, sends CBOR frames, and can stop the radio. |

`park` is a loop on `app_main`. `parkTask` is a loop on `mag_tcp` after a listen failure. Neither call creates a new task.

| Symbol | Meaning |
|--------|---------|
| `s_sample_q` | Queue of `mag_sample_msg_t`. `mag_sample` posts raw samples. `mag_tcp` takes them. |
| `s_fft_q` | Queue of `mag_fft_msg_t`. `mag_sample` posts one FFT frame. `mag_tcp` takes every frame. |
| `s_req_q` | Command queue of `app_cmd_t`. `mag_tcp` posts a command. `mag_sample` applies it. |
| `s_rsp_q` | Reply queue of `app_cfg_rsp_t`. `mag_sample` posts the applied config. `mag_tcp` waits for it. |
| `s_running` | False keeps the chip in suspend. True means the sample task measures. |
| `s_operative` | True selects operative mode. A start in that mode stops the radio. False is tester mode. |
| `s_full_rate` | True keeps every raw sample for TCP. False thins samples above `kMagRate200Hz`. |
| `s_sensor_ok` | True after a good chip id. False rejects start and config. |
| `s_wifi_stop_armed` | True after an operative start. `mag_tcp` clears the flag and stops the radio. |
| `s_stop_req` | True tells `mag_tcp` to close the listen socket and stop Wi-Fi. |
| `s_sync_warned` | True after one failed auto-sync log. A later success clears it. |
| `s_card_present` | True when `/sdcard` is mounted. False makes card calls return `ESP_OK` and do no I/O. |
| `s_cfg` | Active QMC5883P rate, range, and mode. |
| `s_bus` | I2C object for the magnetometer. |
| `s_mag` in `app_mag.cpp` | `Qmc5883p` driver object. |
| `s_mag` in `app_sd_log.cpp` | Open `FILE` for `mag.bin`. |
| `s_fft` in `app_sd_log.cpp` | Open `FILE` for `fft.bin`. |
| `s_filled` | Sample count in the FFT window. The limit is `kMagFftN`. |
| `s_win_x` | X-axis FFT window. The unit is µT. |
| `s_win_y` | Y-axis FFT window. The unit is µT. |
| `s_win_z` | Z-axis FFT window. The unit is µT. |
| `s_win_abs` | Vector-length FFT window. Each point uses X, Y, and Z. |
| `s_last_sync_us` | Time of the last card flush. The unit is microseconds. |
| `s_raw_div` | Keep-one-of-N divider for raw TCP samples. |
| `s_raw_count` | Raw samples since the last sample that `mag_tcp` keeps. |
| `s_listen_fd` | TCP listen socket. The value `-1` means closed. |
| `s_tcp_task` | Handle of `mag_tcp`. The task clears it before `vTaskDelete`. |
| `s_rx` | One command payload. The capacity is `kMaxCmd`. |
| `s_tx_mem` | One CBOR output frame. The capacity is `kTxCap`. |
| `s_mag_burst` | RAM block of `mag_rec_t`. The writer fills `kMagBurstCount` records, then writes the block. |
| `s_mag_burst_count` | Records stored in `s_mag_burst` and not yet written. |
| `s_samples` | Magnetometer records accepted in the open session. |
| `s_dir` | Session directory. The path form is `/sdcard/sNNNN`. |

| Command | Meaning |
|---------|---------|
| `eCmdConfig` | Apply rate, range, `full_rate`, or `log_mode`. |
| `eCmdStart` | Open the session and enter measure mode. |
| `eCmdStop` | Enter suspend and close the session. |
| `eCmdSave` | Flush both open files. The session stays open. |
| `eCmdNone` | The command text is unknown. The decoder rejects the map. |

| Constant | Meaning |
|----------|---------|
| `kSampleQueueLen` | Depth of `s_sample_q`. The value is 32. |
| `kFftQueueLen` | Depth of `s_fft_q`. The value is 2. |
| `kCmdQueueLen` | Depth of `s_req_q`. The value is 4. |
| `kMagFftN` | FFT length. The value is 128 samples. |
| `kMagFftBins` | Half of `kMagFftN`. The spectrum uses this bin count. |
| `kMagRate200Hz` | Normal-mode output rate. |
| `kMagRate1500Hz` | Continuous-mode output rate. |
| `kMagRange2Ga` | Full-scale range of 2 gauss. |
| `kMagRange8Ga` | Full-scale range of 8 gauss. This is the boot default. |
| `kMagRange12Ga` | Full-scale range of 12 gauss. |
| `kMagRange30Ga` | Full-scale range of 30 gauss. |
| `kQmcPollTimeoutMs` | `readGauss` wait at 200 Hz. The value is 20 ms. |
| `kQmcFastPollTimeoutMs` | `readGauss` wait at 1500 Hz. The value is 4 ms. |
| `kSdAutoSyncMs` | Period between card flushes in measure mode. The value is 60000 ms. |
| `kWifiStartDelayMs` | Delay before the SoftAP starts. The value is 3000 ms. |
| `kWifiTcpPort` | TCP listen port. The value is 3333. |
| `kWifiRawKeepHz` | Target raw-frame rate when `s_full_rate` is false and the rate is above 200 Hz. |
| `kWifiTxPower` | SoftAP transmit-power code. The selected value is `eWifiTx20Dbm`. |
| `kCoreWifi` | Core for `mag_tcp`. The value is 0. |
| `kCoreLog` | Core for `mag_sample`. The value is 1. |
| `kMaxCmd` | Capacity of `s_rx`. The value is 256 bytes. |
| `kTxCap` | Capacity of `s_tx_mem`. The value is 3072 bytes. |
| `kMagBurstCount` | Records in `s_mag_burst`. The value is 16. |
| `kPinMagDrdy` | DRDY GPIO number. The driver polls the status bit. No ISR is attached. |

## Main task interaction

`app_main` starts both tasks. Then it returns. `mag_sample` reads the sensor and writes the card. `mag_tcp` sends commands and takes frames.

```mermaid
flowchart LR
  main["app_main"]
  sample["mag_sample"]
  tcp["mag_tcp"]
  qmc["QMC5883P"]
  card["microSD"]

  main -->|start| sample
  main -->|start| tcp
  qmc -->|readGauss| sample
  sample -->|mag.bin and fft.bin| card
  sample -->|s_sample_q and s_fft_q| tcp
  tcp -->|s_req_q| sample
  sample -->|s_rsp_q| tcp
  tcp -->|operative start| radio["radio off"]
```

## Task overview

`app_main` mounts the card, starts the sensor task, then starts the SoftAP. A Wi-Fi start failure stays in `park`. A missing card or a bad sensor does not block the radio.

```mermaid
flowchart TB
  boot["app_main"]
  boot --> sd["app_sd_init"]
  sd --> mag["app_mag_init"]
  mag --> wait["wait kWifiStartDelayMs"]
  wait --> radio["SoftAP start"]
  radio -->|start fails| mainPark["park on app_main"]
  radio -->|start ok| tcp

  subgraph coreLog["core kCoreLog"]
    sample["mag_sample priority 6 stack 12288"]
  end
  subgraph coreWifi["core kCoreWifi"]
    tcp["mag_tcp priority 5 stack 8192"]
  end

  qmc["QMC5883P on I2C"] --> sample
  sample --> card["microSD session files"]
  sample -->|"s_sample_q kSampleQueueLen"| tcp
  sample -->|"s_fft_q kFftQueueLen"| tcp
  tcp -->|"s_req_q kCmdQueueLen"| sample
  sample -->|"s_rsp_q depth 2"| tcp
  tcp -->|"operative start sets s_wifi_stop_armed"| halt["app_wifi_stop"]
  halt --> tcp
```

Priority and stack size are literals in the `xTaskCreatePinnedToCore` calls. They have no named constants. `s_rsp_q` depth is the literal `2U`.

The Wi-Fi stack and lwIP tasks belong to ESP-IDF. This tree does not create them. No application ISR exists. `kPinMagDrdy` is stored. The driver polls the status bit.

## Sample control

`s_running` false is suspend. `s_running` true is measure. `sampleTask` in `src/app_mag.cpp` owns both states.

```mermaid
stateDiagram-v2
  [*] --> Suspend: app_mag_init leaves the chip in suspend
  Suspend --> Suspend: eCmdStart fails or s_sensor_ok is false
  Suspend --> Measure: eCmdStart and session ok and enterMeasure ok
  Measure --> Measure: eCmdStart while s_running is true
  Measure --> Suspend: eCmdStop
  Suspend --> Suspend: eCmdConfig or eCmdSave
  Measure --> Measure: eCmdConfig or eCmdSave
```

`eCmdStart` calls `app_sd_start_session`, then `enterMeasure`. It clears `s_filled`, sets `s_last_sync_us`, and sets `s_wifi_stop_armed` from `s_operative`.

`eCmdStop` clears `s_running`, calls `enterSuspend`, then `app_sd_stop_session`.

`eCmdConfig` snaps `rate_hz` to `kMagRate200Hz` or `kMagRate1500Hz`. It snaps `range_ga` to `kMagRange2Ga`, `kMagRange8Ga`, `kMagRange12Ga`, or `kMagRange30Ga`. A change calls `reconfigure`. Suspend mode stays in force while `s_running` is false.

`eCmdSave` calls `app_sd_sync`. The sensor mode stays the same.

Each `kMagFftN` samples, the measure state emits one FFT frame. Each `kSdAutoSyncMs`, the measure state calls `app_sd_sync`.

When `s_sensor_ok` is false, `eCmdStart` and `eCmdConfig` fail. `eCmdStop` and `eCmdSave` still run.

## TCP control

`tcpTask` in `src/app_wifi.cpp` owns listen, serve, stop, and park. `app_main` waits `kWifiStartDelayMs` before this task exists.

```mermaid
stateDiagram-v2
  [*] --> Listen: socket bind and listen on kWifiTcpPort
  Listen --> Listen: select timeout 1 s
  Listen --> Serve: accept
  Listen --> TcpPark: socket bind or listen fails
  Serve --> Listen: client socket closes and s_stop_req is false
  Serve --> Stop: s_stop_req or socket error
  Listen --> Stop: s_stop_req
  Stop --> [*]: close listen, esp_wifi_stop, vTaskDelete
  TcpPark --> TcpPark: delay 500 ms
```

Serve drains `s_fft_q`, then `s_sample_q`. It waits on `select` for 200 ms. A frame is a 4-byte length plus CBOR. The command verbs are `config`, `start`, `stop`, and `save`.

After a reply, `app_mag_consume_wifi_stop` reads `s_wifi_stop_armed`. An operative start sets that flag. The TCP task then calls `app_wifi_stop`. A tester start leaves the radio up.

`TcpPark` does not exit. A reboot is required after `Stop`. The comment on `app_wifi_stop` states that limit.

## Task inventory

| Task | Priority | Stack | Entry | Triggers | Blocks on |
|------|----------|-------|-------|----------|-----------|
| app_main | IDF main task | IDF default | `app_main` | reset | `park` delay 1000 ms after Wi-Fi start failure |
| mag_sample | 6 | 12288 | `sampleTask` | `app_mag_init` | `s_req_q` for 200 ms in suspend; `readGauss` poll |
| mag_tcp | 5 | 8192 | `tcpTask` | `app_wifi_start` | listen `select` 1 s; serve `select` 200 ms; socket timeout 1 s |

`mag_sample` is pinned to `kCoreLog`. `mag_tcp` is pinned to `kCoreWifi`. Both tasks call `esp_task_wdt_add`.

## Variables and IPC by task

| Task | Symbol | Type | Access | Storage | Sync | Notes |
|------|--------|------|--------|---------|------|-------|
| mag_sample | `s_sample_q` | queue of `mag_sample_msg_t` | Produce | FreeRTOS queue | queue | Depth `kSampleQueueLen` (32). Drop oldest on full. |
| mag_sample | `s_fft_q` | queue of `mag_fft_msg_t` | Produce | FreeRTOS queue | queue | Depth `kFftQueueLen` (2). Drop oldest on full. |
| mag_sample | `s_req_q` | queue of `app_cmd_t` | Consume | FreeRTOS queue | queue | Depth `kCmdQueueLen` (4). |
| mag_sample | `s_rsp_q` | queue of `app_cfg_rsp_t` | Produce | FreeRTOS queue | queue | Depth 2. Send uses `portMAX_DELAY`. |
| mag_sample | `s_running` | `bool` | R-W | static | none, this task only | False is suspend. True is measure. |
| mag_sample | `s_operative` | `bool` | R-W | static | none, this task only | Default true. `log_mode` updates it. |
| mag_sample | `s_full_rate` | `bool` | R-W | static | none, this task only | Gates `app_wifi_keep_raw`. |
| mag_sample | `s_sensor_ok` | `bool` | R | static | write before the task starts | False blocks start and config. |
| mag_sample | `s_wifi_stop_armed` | `bool` | W | static | reply on `s_rsp_q`, then TCP consumes | Set on operative start. No mutex. |
| mag_sample | `s_cfg` | `qmc5883p_cfg_t` | R-W | static | none, this task only | Rate and range live here. |
| mag_sample | `s_bus`, `s_mag` | `I2C`, `Qmc5883p` | R-W | static | none, this task only | I2C port from `makeMagI2cCfg`. |
| mag_sample | `s_filled` | `uint16_t` | R-W | static | none, this task only | Counts toward `kMagFftN`. |
| mag_sample | `s_win_x`, `s_win_y`, `s_win_z`, `s_win_abs` | `float[kMagFftN]` | W | static BSS | none, this task only | FFT input window. |
| mag_sample | `s_last_sync_us` | `int64_t` | R-W | static | none, this task only | Period is `kSdAutoSyncMs`. |
| mag_sample | `s_sync_warned` | `bool` | R-W | static | none, this task only | Limits repeat sync logs. |
| mag_sample | `s_raw_div`, `s_raw_count` | `uint16_t` | R-W | static in `app_wifi.cpp` | none, this task only | `kWifiRawKeepHz` sets the divider above `kMagRate200Hz`. |
| mag_tcp | `s_sample_q` | queue of `mag_sample_msg_t` | Consume | FreeRTOS queue | queue | `app_mag_pop_sample`, no wait. |
| mag_tcp | `s_fft_q` | queue of `mag_fft_msg_t` | Consume | FreeRTOS queue | queue | `app_mag_pop_fft`, no wait. FFT frames skip the raw divider. |
| mag_tcp | `s_req_q` | queue of `app_cmd_t` | Produce | FreeRTOS queue | queue | Send timeout 500 ms. |
| mag_tcp | `s_rsp_q` | queue of `app_cfg_rsp_t` | Consume | FreeRTOS queue | queue | Wait limit 4000 ms. Stale replies are dropped first. |
| mag_tcp | `s_wifi_stop_armed` | `bool` | R-W | static | after `s_rsp_q` | `app_mag_consume_wifi_stop` clears it. |
| mag_tcp | `s_stop_req` | `volatile bool` | R-W | static | same task in this tree | `app_wifi_stop` sets it and shuts down `s_listen_fd`. |
| mag_tcp | `s_listen_fd` | `int` | R-W | static | same task | `-1` means closed. |
| mag_tcp | `s_tcp_task` | `TaskHandle_t` | W | static | same task | Cleared before `vTaskDelete`. |
| mag_tcp | `s_rx` | `uint8_t[kMaxCmd]` | W | static | same task | Command payload. `kMaxCmd` is 256. |
| mag_tcp | `s_tx_mem` | `uint8_t[kTxCap]` | W | static | same task | CBOR output. `kTxCap` is 3072. |
| mag_sample via SD | `s_card_present` | `bool` | R | static | none, sample task calls the writer | False makes later card calls return `ESP_OK`. |
| mag_sample via SD | `s_mag`, `s_fft` | `FILE*` | R-W | static | none, one caller task | `mag.bin` and `fft.bin`. |
| mag_sample via SD | `s_mag_burst` | `mag_rec_t[kMagBurstCount]` | R-W | static BSS | none, one caller task | `kMagBurstCount` is 16. `app_sd_sync` flushes it. |
| mag_sample via SD | `s_mag_burst_count` | `uint8_t` | R-W | static | none, one caller task | Records in the RAM block. |
| mag_sample via SD | `s_samples` | `uint32_t` | R-W | static | none, one caller task | Logged at session close. |
| mag_sample via SD | `s_dir` | `char[kDirLen]` | R-W | static | none, one caller task | Path `/sdcard/sNNNN` from `SEQ.TXT`. |

Config names that change behavior: `kMagRate200Hz`, `kMagRate1500Hz`, `kMagRange2Ga`, `kMagRange8Ga`, `kMagRange12Ga`, `kMagRange30Ga`, `kMagFftN`, `kQmcPollTimeoutMs`, `kQmcFastPollTimeoutMs`, `kSdAutoSyncMs`, `kWifiStartDelayMs`, `kWifiTcpPort`, `kWifiRawKeepHz`, `kWifiTxPower`, `kCoreWifi`, `kCoreLog`.

## State inventory

| State | Entry actions | Exit actions | Outgoing events |
|-------|---------------|--------------|-----------------|
| Suspend | Boot uses suspend mode. `eCmdStop` calls `enterSuspend`. | `enterMeasure` on a good start. | `eCmdStart`, `eCmdConfig`, `eCmdSave`, `eCmdStop` |
| Measure | Open the session. Call `enterMeasure`. Clear the FFT count. Arm Wi-Fi stop when operative. | Clear `s_running`. Call `enterSuspend`. Close the session. | Sample, FFT at `kMagFftN`, sync at `kSdAutoSyncMs`, commands |
| Listen | Create the TCP socket. Bind `kWifiTcpPort`. Listen for one client. | Close `s_listen_fd`. | Accept, `s_stop_req`, bind or listen failure |
| Serve | `accept` one client. Set socket timeouts to 1 s. | `close` the client socket. | Drain queues, CBOR command, `s_stop_req`, socket error |
| Stop | `s_stop_req` is true. | `esp_wifi_stop`, then `vTaskDelete`. | None. The task is gone. |
| TcpPark | Listen socket setup fails. | None. | Delay 500 ms, then the same state. |
| Card absent | `app_sd_init` fails. `s_card_present` is false. | None in this boot. | Card calls return `ESP_OK` and do no I/O. |
| Card idle | Mount succeeds. File pointers are null. | `app_sd_start_session` opens both files. | `eCmdStart` |
| Card session | Write headers `MAGBIN01` and `FFTBIN01`. | `app_sd_sync`, then `fclose`. | Mag records, FFT records, `eCmdSave`, auto sync, `eCmdStop` |

## Variables by state

| State | Symbol | Type | Access | Storage | Sync | Notes |
|-------|--------|------|--------|---------|------|-------|
| Suspend | `s_running` | `bool` | R | static | this task | Must be false. |
| Suspend | `s_req_q` | queue | Consume | FreeRTOS queue | queue | Wait 200 ms. |
| Suspend | `s_cfg` | `qmc5883p_cfg_t` | R-W | static | this task | Config writes suspend mode to the chip. |
| Suspend | `s_sensor_ok` | `bool` | R | static | this task | Guards start and config. |
| Measure | `s_running` | `bool` | R-W | static | this task | Cleared by `eCmdStop` or a failed path does not set it. |
| Measure | `s_filled` and `s_win_*` | count and float window | R-W | static | this task | Reset on start and on a rate or range change. |
| Measure | `s_sample_q`, `s_fft_q` | queues | Produce | FreeRTOS queue | queue | Raw path uses `app_wifi_keep_raw`. |
| Measure | `s_last_sync_us` | `int64_t` | R-W | static | this task | Compared with `kSdAutoSyncMs`. |
| Measure | `s_wifi_stop_armed` | `bool` | W | static | reply queue | Equals `s_operative` at start. |
| Measure | `s_mag`, `s_fft`, `s_mag_burst` | files and RAM block | W | static | one caller task | Absent card skips the writes. |
| Listen | `s_listen_fd` | `int` | R-W | static | this task | `select` period is 1 s. |
| Listen | `s_stop_req` | `volatile bool` | R | static | this task | Ends the accept loop. |
| Serve | `s_rx`, `s_tx_mem` | byte buffers | W | static | this task | One client at a time. |
| Serve | `s_sample_q`, `s_fft_q` | queues | Consume | FreeRTOS queue | queue | FFT first, then raw samples. |
| Serve | `s_req_q`, `s_rsp_q` | queues | Produce and consume | FreeRTOS queue | queue | `app_mag_request`. |
| Stop | `s_stop_req`, `s_listen_fd` | flag and socket | R-W | static | this task | Shutdown unblocks `select`. |
| Card session | `s_samples`, `s_dir` | count and path | R-W | static | one caller task | Sequence file is `/sdcard/SEQ.TXT`. |

## Open points

- The diagram names states from flags. The source has no `eState` enum.
- ESP-IDF creates Wi-Fi and TCP/IP tasks. Their priorities are not in this tree, so those tasks are not nodes.
- `s_wifi_stop_armed` has no mutex. The code reads it only after a reply on `s_rsp_q`.
- `app_wifi_stop` runs on `mag_tcp` after an operative start. No other caller is in this tree.
- The card writer has no mutex. Only `mag_sample` calls it, from the command path and from the sample path.
- `readGauss` timeout is `kQmcPollTimeoutMs` or `kQmcFastPollTimeoutMs`. The wait sits inside the sensor driver, not in `sampleTask`.
