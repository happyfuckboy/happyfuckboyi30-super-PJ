# happyfuckboyi30 super PJ

i30 GD 순정 내비(표준형 2세대) 개조·분석 프로젝트. 같은 기기를 연구하는 사람을 위해 버전 식별자와 분석 노트를 공개한다.

## 대상 기기
차량은 2014년식이지만 기기 식별자는 **GD13MY**(i30 2013 [표준형 2세대], WinCE 6.0 · ARM). 설정 화면에서 읽은 값:

| 항목 | 내 차 | 공식 마지막 버전 |
|---|---|---|
| S/W VER | GD13MY.KOR.SOP.00.043 | GD13MY.KOR.SOP.00.061 |
| FIRMWARE VER | GD13_I.KOR.SOP.150226.013 | — |
| NAVI APP VER | GD13MY.KOR.SOP.200616.14 | — |
| MAP VER | KOR.13.50.53 | KOR.18.42.62 (2025.04) |

GD14MY(i30 2014)는 BSP·MICOM이 달라 호환되지 않으니 식별자를 꼭 확인할 것.

## 목표
속도 개선, UI 바꾸기, Android Auto

## 순서
1. 순정 00.061 파일 받기 (i30 2013 [표준형 2세대])
2. 원본 보관 후 복사본 분석
3. 차에 순정 00.061 먼저 설치
4. 메뉴 그림 하나만 바꿔 개조 파일을 받아 주는지 시험
5. 본격 개조

## 규칙
- 순정 펌웨어와 업데이터 프로그램은 올리지 않는다
- BSP · MICOM(부팅 · 차량 신호)은 건드리지 않는다
- GD14MY(i30 2014)나 다른 차종 파일을 섞지 않는다

## 분석 노트
- [install.exe 정적 분석](docs/install-exe-분석.md): 설치 프로그램에 **화면 10지점 터치 시퀀스로 explorer.exe(바탕화면)를 띄우는 히든 제스처**가 있음(Ghidra 12.2 분석). 암호 서명 없음.

## 참고
- [OASIS](https://github.com/illililiiililii/i30-gen2-android-auto): 같은 GD13MY 펌웨어 분석, 실차 설치는 미검증
