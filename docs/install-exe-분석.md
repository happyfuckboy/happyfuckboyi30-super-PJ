# install.exe 정적 분석 노트

대상: 공식 펌웨어 **GD13MY.KOR.SOP.00.061** 패키지의 `install.exe` (AVNRecovery.exe가 USB/DiskA/DiskB에서 실행하는 설치 프로그램).

## 바이너리 개요
| 항목 | 값 |
|---|---|
| 포맷 | PE32, WinCE-GUI (subsystem 9) |
| Machine | 0x1C2 (ARM Thumb-capable), 실제 `.text`는 ARM 모드로 디스어셈블됨 |
| ImageBase | 0x10000 |
| 크기 | 346,112 bytes |
| 암호 서명 | **없음** (무결성은 .ver의 CRC32 · install.exe의 MD5뿐) |
| import | COREDLL.dll을 **ordinal로만** 가져옴 (이름 없음) |

식별한 ordinal(인자 패턴으로 추정): `Ordinal_480` ≈ ShellExecuteEx, `Ordinal_1047` ≈ memset.

## 핵심 발견: explorer.exe를 띄우는 히든 제스처
함수 `FUN_00021e58` (VA 0x21e58). 꼬리에서 SHELLEXECUTEINFO를 구성해 탐색기를 실행한다:

```c
sei.cbSize = 0x3c;              // sizeof(SHELLEXECUTEINFO)
memset(&sei + 8, 0, 0x38);
sei.lpVerb = "open";           // @0x2207c -> 0x4add4
sei.lpFile = "explorer.exe";   // @0x22078 -> 0x4cc5c
sei.fMask  = 0x40;
sei.nShow  = 1;                // SW_SHOWNORMAL
Ordinal_480(&sei);            // == ShellExecuteEx : WinCE 탐색기 실행
```

바로 앞의 **진입 조건**:

```c
iVar4 = 0;
do {
    if (func_0x00038804(buf, coord[0], coord[1]) == 0) return;  // 히트테스트 실패 시 즉시 종료
    iVar4++; coord += 2; buf += 0x10;
} while (iVar4 < 10);                                           // 10개 모두 통과해야
// → ShellExecuteEx(explorer.exe)
```

- `func_0x00038804`은 저장된 입력이 기대 영역 안인지 검사하는 **좌표 히트테스트**로 보인다.
- 함수 안에 800×480 화면 좌표 상수가 가득(0x320=800, 0x1e0=480, 0x2bc=700, 0x17c=380, 0x15e=350, 0x1c2=450, 0x64=100 …) → 10개 터치 영역을 하드코딩한 **시크릿 탭 시퀀스**로 해석됨.
- `FUN_00021e58`은 직접 `bl` 호출 참조가 없다 → 함수 포인터(콜백)로 간접 등록된다. 터치 좌표 버퍼는 `.data`(0x59f18~)로 런타임에 채워지므로 정적 분석에서는 0.

### 해석
설치 UI(install.exe) 안에, 펌웨어를 수정하지 않고도 **화면 특정 10지점을 순서대로 터치하면 바탕화면(explorer.exe)이 뜨는 엔지니어링 경로**가 존재한다. 첫 실차 시험 후보 (a)의 근거.

## 곁다리
- `StopSPI2.exe` 문자열("run stopspi2..", "can't execute stopspi2")은 실행 코드가 아니라 **로그 메시지 썽크 테이블**(`ldr r1,[msg]; ldr r0,[tag]; bl 출력; b 공통`)에 있다.
- `/temp/upgrade.log`, `/install.a`, `/DiskA`~`/DiskB` 등 설치 플래그·경로 문자열 확인.

## 남은 일
- 10개 좌표 영역을 복원해 실제 터치 시퀀스를 알아내기 (`FUN_00021e58` 앞부분의 스택 테이블 + `func_0x00038804` 비교 로직 디컴파일).
- `FUN_00021e58`을 등록하는 콜백 설정 코드 추적 → 어느 화면/상태에서 제스처가 활성인지 확정.

## 사용한 분석 도구 · 환경
- **Ghidra 12.2 PUBLIC** (build 20261016) — headless(`analyzeHeadless`) + Java GhidraScript. Ghidra 12.2는 Jython을 기본 포함하지 않아 PyGhidra(Python3) 또는 `.java` 스크립트를 써야 한다.
- **JDK 25.0.5.1+2** (Eclipse Temurin) — Ghidra 12.2는 JDK **25+** 필요(21 아님).
- **Python 3.12** + `pefile`, `capstone` — PE 헤더·import 테이블 확인.
- OS: Windows 11. 설치 위치 `C:\Tools\ghidra`, `C:\Tools\jdk25`.
