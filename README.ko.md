# PadChop + Logic Pro용 MPC Studio 2

[English](README.md) · **한국어**

음악을 들으면서 패드로 샘플을 자르고 바로 연주하는 Logic Pro용 무료 샘플러와, **Akai MPC Studio 2 (mk2)** 를 Logic Pro 컨트롤 서피스로 쓰게 해 주는 스크립트입니다.

![PadChop](PadChop/screenshots/main-ko.png)

> **베타입니다.** Apple 실리콘 Mac, macOS 26, Logic Pro 13.0, MPC Studio 2 한 대에서만 직접 써 봤습니다. 다른 환경에서 문제가 있으면 [Issues](https://github.com/orbitn-n3/PadChop/issues)에 알려 주세요.

두 부분으로 되어 있습니다.

1. **컨트롤 서피스 스크립트**: 버튼, 조그 휠, 패드, LED를 Logic에 연결합니다. 별도 앱 없이 Logic이 직접 읽습니다.
2. **PadChop**: 음악을 들으면서 패드로 자르고 바로 연주하는 AU 악기입니다. MPC가 없어도 마우스나 다른 MIDI 패드로 쓸 수 있습니다.

## 설치

macOS 11 이상, Apple 실리콘과 Intel을 지원하도록 만들었습니다.

1. [Releases](https://github.com/orbitn-n3/PadChop/releases)에서 `PadChop-0.9.1.pkg`를 내려받습니다.
2. 프로젝트를 저장하고 Logic Pro를 종료합니다.
3. 설치 파일을 엽니다. 아직 Apple 공증을 받지 않아 macOS가 막습니다. **시스템 설정 > 개인정보 보호 및 보안** 맨 아래에서 **그래도 열기**를 누르세요.
4. MPC Studio 2가 없으면 설치 화면에서 그 항목을 빼도 됩니다.
5. Logic Pro를 엽니다.

사용자 계정에만 설치되고 관리자 암호는 필요 없습니다. MPC 소프트웨어(MPC 3, MPC Beats)는 같은 LED를 제어하므로 함께 켜지 마세요.

### 제거

아래 두 개를 휴지통에 버리고 Logic을 다시 시작합니다.

```
~/Library/Audio/Plug-Ins/Components/PadChop.component
~/Music/Audio Music Apps/MIDI Device Scripts/Akai Professional/MPC Studio.device
```

`~/Music/PadChop`에는 녹음한 샘플이 있습니다. 이 샘플을 쓰는 Logic 프로젝트가 있으면 지우지 마세요.

# PadChop 사용법

### 준비
1. 소프트웨어 악기 트랙을 만들고 악기 슬롯에서 **AU 악기 > orbitn.n3 > PadChop**을 고릅니다.
2. PadChop 트랙이 선택된 상태여야 패드가 PadChop으로 들어갑니다.

### Logic 트랙을 실시간으로 자르기
1. PadChop 창 오른쪽 위 **Side Chain**에서 자를 트랙을 고릅니다.
2. **녹음**(MPC: Shift + Sample Select)을 누르고 Logic을 재생합니다.
3. 들으면서 원하는 순간마다 아무 패드나 칩니다. 칠 때마다 조각이 하나씩 생깁니다.
4. Logic을 멈추면 패드 1, 2, 3…이 바로 그 조각들을 연주합니다.

### 오디오 파일 자르기
1. 파일을 창에 끌어다 놓습니다(최대 6분).
2. **차핑 모드**(MPC: Sample Select)를 켜고 아무 패드나 치면 재생이 시작되고, 그 자리가 1번 조각이 됩니다. 인트로를 건너뛰려면 먼저 파형에서 시작할 곳을 클릭하세요.
   - **첫 패드로 시작**을 끄면 패드로는 시작되지 않고, **재생**(MPC: Tune)을 눌러야 시작됩니다.
3. 재생되는 동안 패드를 칠 때마다 잘립니다.
4. 재생을 멈추면 패드로 연주합니다.

### 화면
첫 화면에는 자주 쓰는 것만 있습니다. **더보기**를 누르면 나머지 설정(음정 · 템포, 패드 · 연주)이 나오고, **돌아가기**로 돌아옵니다.

### 템포 (파형 바로 아래 줄)
샘플을 가져오면 원래 템포를 자동으로 찾고, **소리는 원본 그대로** 둡니다. 어떻게 맞출지는 셋 중 하나만 고릅니다.

| 선택 | 뜻 |
|---|---|
| 원본 | 바꾸지 않음. 파형이 회색 |
| Logic 120 | Logic 프로젝트 템포에 맞춤 (팔로우 템포). 숫자는 지금 프로젝트의 템포 |
| 직접 | 원하는 만큼 25~400% (타임 플렉스) |

- 길이가 바뀌면 파형이 **하늘색**이 되고 `WARP 83.3 %`가 붙습니다. MPC 화면의 파형 색도 같이 바뀝니다.
- 샘플 템포 옆에 근거가 나옵니다: 자동으로 찾음 / Logic에서 녹음(그때의 프로젝트 템포) / 직접 입력 / 못 찾음.
- 두 배나 절반으로 잘못 찾았으면 **/2**, **x2**. 숫자를 눌러 직접 입력할 수도 있습니다.
- ▶ 재생도 패드와 같은 소리(템포와 음정이 적용된 상태)로 들립니다.

### 음정 · 키
기본 소리는 MPC 방식입니다. 음정을 내리면 느리고 묵직해지고, 올리면 빨라집니다. 소리를 다시 만들지 않아 타격감이 그대로입니다.

| 조작 | 기능 |
|---|---|
| 음정 − / + | 반음씩 이동. **전체**(기본)는 모든 패드, **이 패드**는 마지막에 친 패드만. 패드의 숫자는 전체 음정까지 합친 실제 음정입니다(전체 −4에서 한 패드를 +1 하면 −3). 전체를 다시 움직이면 그 패드도 같이 움직입니다 |
| 미세 | 센트 단위 조율 (더블클릭하면 0) |
| 키 맞춤 | 샘플의 키와 조율을 분석해서 **곡** 칸의 키로 가까운 방향으로 옮깁니다 |
| 듣고 찾기 | Side Chain 트랙을 12초 듣고 곡의 키를 찾습니다 |
| 음정 바꿔도 길이 유지 | 기본은 꺼짐. 켜면 길이는 그대로지만 소리를 다시 만들어서 타격음이 조금 부드러워집니다. 템포를 Logic에 맞추면 자동으로 적용됩니다 |

Logic은 프로젝트의 조표를 플러그인에 알려주지 않습니다. 그래서 곡의 키는 목록에서 고르거나 **듣고 찾기**로 정합니다. 한 번 정하면 프로젝트에 저장됩니다.
자동으로 찾은 샘플 키가 틀리면 **샘플** 칸에서 직접 고르세요.

### 연주 기능
| 조작 | 기능 |
|---|---|
| Note Repeat를 누른 채 패드 | 박자에 맞춰 반복 (Logic이 재생 중이면 마디에 맞춤) |
| Note Repeat를 누른 채 터치 스트립 | 반복 속도 1/4 ~ 1/32T |
| Shift + 16 Level | 16레벨 튠: 마지막 조각을 16가지 음정으로 연주. 패드 8이 원래 음. 키를 알면 그 키의 음만 사용 |
| Program Select를 누른 채 조그 | 마지막에 친 패드의 음정 (반음씩) |
| 벨로시티 | 켜면 세게 칠수록 크게, 끄면 항상 같은 크기 |
| 거꾸로 · 필터 · 페이드 · 크기 · 좌우 | 패드마다 따로 |
| 음색 | 옛 샘플러처럼 12비트로 (따뜻하게 / 거칠게) |

### 다듬기
| 조작 | 기능 |
|---|---|
| Sample Start를 누른 채 조그 | 마지막에 친 조각의 시작점 이동 (한 칸 2ms) |
| Sample End를 누른 채 조그 | 끝점 이동 |
| Shift + Erase | 마지막에 친 조각 삭제 |
| Tune | PadChop 재생/정지 |
| 파형: 선 끌기 / 더블클릭 / 오른쪽 클릭 | 이동 / 자르기 / 삭제 |

- **타격음에 붙이기**: 조금 늦거나 일찍 쳐도 가장 가까운 타격음에 맞춥니다. 정확히 친 자리에서 자르려면 끄세요.
- **탭 보정**: 계속 늦게 잘리면 값을 올리세요.
- **조각 끌어내기**: 조각들을 WAV로 만들어 Logic 트랙이나 샘플러로 끌어다 놓습니다. 클릭하면 `~/Music/PadChop/Slices`에 저장만 합니다.
- 녹음은 `~/Music/PadChop/Recordings`에 저장되고 Logic 프로젝트는 이 파일을 참조합니다. 지우거나 옮기지 마세요.

# 컨트롤 서피스

설치하고 Logic을 열면 Logic Pro > 컨트롤 서피스 > 설정에 **MPC Studio**가 자동으로 나타납니다.

## 버튼

| 버튼 | 기본 | Shift + |
|---|---|---|
| Play | 재생 | – |
| Play Start | 처음부터 재생 | 왼쪽 로케이터부터 재생 |
| Stop | 정지 | 처음으로 이동 |
| Rec | 녹음 | 플래시백 캡처(방금 연주한 것 되살리기) |
| Overdub | 사이클 | 오토펀치 |
| << / >> | 되감기 / 앞으로 | 이전 / 다음 마커 |
| < / > | 디비전 단위 이동 | 선택 리전 넛지 |
| Locate | 마커 생성 | 선택 영역으로 사이클 |
| TC On/Off | 메트로놈 | 카운트인 |
| Tap Tempo | 탭 템포 | 저지연 모드 |
| Undo | 실행 취소 | 다시 실행 |
| Copy | 리전 반복 | 복사 |
| Erase | 삭제 | PadChop 조각 삭제 |
| Quantize | 퀀타이즈 | 퀀타이즈 해제 |
| Note Repeat | (누르는 동안) PadChop 노트 리피트 | Logic 노트 리피트 |
| Sample Start / End | 왼쪽 / 오른쪽 로케이터 설정 | 펀치 인 / 아웃 설정 |
| Pad Mute | 선택 트랙 뮤트 | 선택 트랙 솔로 |
| Track Select | (누른 채 조그) 트랙 선택 | 녹음 활성화 |
| Automation R/W | 오토메이션 Read | 오토메이션 Touch |
| + / − | 다음 / 이전 트랙 | 다음 / 이전 패치 |
| Program Select | 악기 창 (누른 채 조그: 패드 음정) | 모든 플러그인 창 |
| Main | 믹서 | Smart Controls |
| Browse | 브라우저 | 인스펙터 |
| Mode | 피아노 롤 | 스텝 시퀀서 |
| Sample Select | PadChop 차핑 모드 | PadChop 녹음 |
| Tune | PadChop 재생/정지 | 오디오 트랙 편집기 |

## 조그 휠

| 조작 | 기능 |
|---|---|
| 돌리기 | 되감기 / 앞으로 |
| Shift + 돌리기 | 디비전 단위 이동 |
| Track Select + 돌리기 | 트랙 선택 |
| Zoom + 돌리기 | 가로 확대/축소 |
| Shift + Zoom + 돌리기 | 세로 확대/축소 |
| 누르기 | 화면 맞춤 (Shift: 재생/정지) |

## 패드 · 터치 스트립 (스크립트가 직접 처리)

- 패드 1~16 = C1(36)부터 반음 순서. 드럼 머신 디자이너 기본 배열과 같습니다.
- Pad Bank A/B/C/D: 16음씩 위로 이동. 뱅크마다 패드 색이 다릅니다.
- Full Level: 벨로시티 127 고정. 16 Level: 마지막에 친 음을 16단계 벨로시티로 연주(Shift와 함께 누르면 PadChop 16레벨 튠).
- 터치 스트립: 선택 트랙 볼륨. Touch Strip 버튼을 누를 때마다 볼륨 → 팬 → 센드 1 → 센드 2 순서로 바뀝니다.

## 언어

PadChop 창 위쪽에서 한국어, English, 日本語를 고릅니다. **자동**은 Mac의 언어를 따릅니다.
MPC 화면은 Logic을 시작할 때 PadChop의 언어를 읽습니다(한국어 또는 영어). 처음에는 영어로 나올 수 있습니다. PadChop을 한 번 불러온 뒤 Logic을 다시 시작하면 맞춰집니다. 고정하려면 `config.lua`의 `LANGUAGE`를 `'ko'`나 `'en'`으로 바꾸세요.

## 바꾸기

- Logic 안에서: Logic Pro > 컨트롤 서피스 > 컨트롤러 할당
- 스크립트에서: `config.lua`의 `MAP` 표. 새 버전을 설치하면 고친 파일은 `config.lua.previous`로 남습니다. `keyCmd`는 Logic 키 명령 번호입니다(Logic Pro 13.0에서 확인).

## LCD 화면

- 위쪽: 방금 누른 기능 이름과 상태(켜짐/꺼짐). 터치 스트립을 만지면 볼륨, 팬, 센드 값과 막대.
- 위쪽(PadChop을 쓰는 동안): 녹음 파형, 자른 자리, 지금 친 조각.
- 아래쪽: 패드 뱅크, FULL, 16, SHIFT, 터치 스트립이 조절하는 항목.

글자를 바꾸려면 `config.lua`의 `LABEL` 표를 고친 뒤 `python3 tools/make_font.py "<config.lua 경로>"`를 실행합니다(새 글자를 글꼴에 추가합니다). [D2Coding](https://github.com/naver/d2codingfont) 글꼴과 Pillow가 필요합니다.

## 빌드와 테스트

Xcode Command Line Tools와 CMake가 필요합니다. JUCE 8.0.4는 자동으로 내려받습니다. 이미 있으면 `-DJUCE_DIR=<경로>`를 붙이세요.

```
cmake -S PadChop -B build -DCMAKE_BUILD_TYPE=Release -DPADCHOP_CHECK=ON
cmake --build build --target PadChop_AU PadChopCheck -j 8
PadChop/tests/run.sh
PadChop/tests/check.sh build PadChop/screenshots full
auval -v aumu Pchp Glen
lua tests/test.lua "MIDI Device Scripts/Akai Professional/MPC Studio.device/config.lua"
installer/build.sh          # 설치 파일을 dist/에 만듭니다
```

하드웨어 번호 출처: [bcrowe306/MPC-Studio-Mk2-Midi-Sysex-Charts](https://github.com/bcrowe306/MPC-Studio-Mk2-Midi-Sysex-Charts)

## 후원

PadChop은 무료입니다. 도움이 되었다면 [커피 한 잔 사주기 ☕](https://buymeacoffee.com/orbitn.n3)로 응원해 주세요.

## 라이선스

[GNU AGPL v3](LICENSE)를 따르는 자유 소프트웨어이며 보증은 없습니다. 함께 쓴 소프트웨어와 글꼴은 [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)에 있습니다.

Akai Professional, inMusic, Apple과 관계없는 프로그램입니다. Akai, MPC, Logic Pro는 각 회사의 상표이며, 호환되는 제품을 설명하는 데에만 썼습니다.
