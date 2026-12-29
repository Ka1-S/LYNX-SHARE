---
source: d9c02627e2
review: machine-translated parts (.agr and .scr rows, round 190zx), native review due in 0.1.36; export with video, sections, converter: machine-translated in round 193c, native review due in 0.1.36
---
LYNX SHARE는 프로젝트를 `.lynx` 파일로 저장합니다. 다른 프로그램의 프로젝트도 열고, 흔히 쓰는 오디오 파일을 불러오며, 오디오와 MIDI, 다른 프로그램용 프로젝트를 내보냅니다. 표에 0.1.33 알파의 모든 형식이 있습니다.

다른 프로그램 형식으로 연 프로젝트는 가져온 것입니다. 이때 `파일 › 저장`는 `.lynx` 파일을 어디에 쓸지 묻고, 원본 파일은 절대 바뀌지 않습니다.

## 다른 프로그램의 프로젝트 열기

1. `파일 › 열기...`(`Ctrl+O`)을 선택합니다.
2. `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx`, `.mmp`, `.mmpz`, `.mid`, `.zip` 또는 트래커 모듈(`.mod`, `.xm`, `.s3m`, `.it`) 파일을 고릅니다.
3. `도움말 › 마지막 프로젝트 가져오기 보고서`를 선택해 근사치로 처리했거나 빠진 항목을 확인합니다.
4. `파일 › 저장`를 선택하고 `.lynx` 파일을 쓸 위치를 고릅니다.

## 형식

| 형식 | 열기 | 저장 / 내보내기 | 참고 |
|---|---|---|---|
| `.lynx` | `파일 › 열기...` | `파일 › 저장`, 자동 저장 포함 | LYNX SHARE 고유의 프로젝트 형식(JSON). `파일 › 이전 LYNX용 사본 저장...`는 0.1.27, 0.1.28, 0.1.29, 0.1.30, 0.1.31 또는 0.1.32에서 열 수 있는 사본을 쓰고, 그 버전이 유지하지 못하는 것을 목록으로 보여 줍니다 |
| `.zip` | `파일 › 열기...`이 폴더에 풀고 그 안의 프로젝트를 엽니다 | `파일 › 내보내기 › 압축 루프 패키지...` | FL Studio의 압축 루프 패키지도 엽니다 |
| `.lynxpack` | 요약을 보여 준 뒤 엽니다. 파트는 호스트의 프로젝트에 병합됩니다 | `파일 › 온라인 세션 › 프로젝트 보내기...` | [온라인 세션](/wiki/online-sessions/)에서 보낸 프로젝트 또는 파트입니다. 서드파티 플러그인 파트는 오디오 렌더링과 플러그인 설정으로 전달됩니다 |
| `.flp` | `파일 › 열기...` | `파일 › 내보내기 › FL Studio 프로젝트...`, FL Studio 2026 프로젝트 또는 압축 루프 패키지 | 기본 플러그인은 정확도가 제각각인 재현 엔진으로 재생됩니다. FLEX 팩은 열지 않습니다. 내보낼 때 LYNX 전용 악기와 이펙트는 오디오로 렌더링하거나 가장 가까운 FL 플러그인으로 바꾸고, 모듈레이터는 뺍니다. [FL Studio에서 넘어오기](/wiki/coming-from-fl-studio/)를 참고하세요 |
| `.flm` | `파일 › 열기...` | `파일 › FL Studio Mobile 프로젝트(.flm)로 사본 저장...` | FL Studio Mobile 프로젝트. 일부만 가져옵니다. MiniSynth, Transistor Bass, 3x Osc, GMSynth, SuperSaw, DW Sampler, Slicer, DirectWave 외의 악기는 내장 신스로 재생됩니다. 내보내기는 사본입니다. 노트, 템포, 믹서, FL Studio Mobile 고유의 악기, DW Sampler, 3x Osc, 드럼 키트, 이펙트, 그리고 믹서 레벨과 팬, 이펙트, DW Sampler와 GMSynth의 오토메이션이 유지되고 샘플은 옆에 놓입니다. 사본에서 그 밖의 악기는 노트가 MiniSynth에 남고, FLM 모듈이 없는 이펙트와 그 밖의 대상(신스 자체의 노브, 서드파티 플러그인)의 오토메이션은 빠집니다. 저장하기 전에 창에 모두 나열됩니다. |
| `.als` | `파일 › 열기...`, Live 11과 12의 세트 | `파일 › 내보내기 › Ableton Live 세트 (.als)...`, Live 12 또는 Live 11용 | 가져올 때 LYNX SHARE에 대응하는 것이 없는 Live 디바이스는 빠집니다. 내보낼 때 LYNX SHARE 자체의 악기와 이펙트는 변환되지 않고(Helix는 Wavetable이 됩니다), 이펙트 파라미터 오토메이션과 인서트 간 라우트는 빠집니다. [Ableton Live에서 넘어오기](/wiki/coming-from-ableton/)를 참고하세요 |
| `.dawproject` | `파일 › 열기...` | `파일 › 내보내기 › DAWproject (.dawproject)...` | Bitwig, Studio One, Cubase 등이 쓰는 개방형 교환 형식: 트랙, 폴더, 클립, 노트, 워프 마커가 있는 오디오, 오토메이션, 템포, 마커, 센드가 있는 믹서, 상태가 담긴 VST3, VST2, CLAP 플러그인. 가져올 때는 노트 이펙트와 MIDI 표현이 빠지고, 내보낼 때는 클립 그리드, 다른 어레인지먼트, 노트별 세부 정보 일부가 빠집니다. 두 방향 모두 빠진 것을 목록으로 보여 줍니다 |
| `.band` | `파일 › 열기...`(패키지, 그 안의 `projectData` 파일 또는 그 zip) | 불가 | GarageBand 10 또는 GarageBand for iOS 프로젝트를 심플 레이아웃 트랙으로 엽니다. 일부 지원: 악기 트랙은 내장 신스와 드럼으로 재생됩니다(GarageBand for iOS에서 만든 Sampler 악기는 예외). GarageBand 11 및 이전 버전의 프로젝트는 읽을 수 없습니다 |
| `.blx` | `파일 › 열기...` 또는 심플 레이아웃의 `폴더...` 가져오기로 그 폴더 | 불가 | Cakewalk 또는 Sonar가 내려받은 BandLab 프로젝트를 리전, 템포, 키, 믹스, 볼륨과 팬 오토메이션, 흔한 이펙트와 함께 심플 레이아웃 트랙으로 엽니다. 일부 지원: BandLab의 악기 소리와 다른 페달은 가져오기 보고서에 목록으로 나옵니다 |
| `.mmp`, `.mmpz` | `파일 › 열기...`, 창에 끌어다 놓기, 또는 브라우저에서 더블클릭 | 불가 | LMMS 1.2와 1.3 프로젝트를 패턴이 있는 Song Editor 트랙, Beat/Bassline (Pattern) 에디터의 패턴, 샘플 트랙, 볼륨, 팬, 피치, 믹서 레벨, 템포의 오토메이션, 센드가 있는 FX 믹서로 엽니다. TripleOscillator는 3x Osc, AudioFileProcessor는 Sampler, Kicker는 LYNX Kick, Sf2 Player는 LYNX Soundfont로 재생됩니다. 일부 지원: 다른 악기는 빈 Sampler 채널이 되고, LADSPA 이펙트, 대부분의 LMMS 이펙트, DrumSynth 샘플, 컨트롤러는 가져오기 보고서에 목록으로 나옵니다 |
| `.mid`, `.midi` | `파일 › 열기...`은 새 프로젝트를 만듭니다. `파일 › 가져오기 › MIDI 파일...`과 피아노 롤은 현재 프로젝트로 가져옵니다 | `파일 › 내보내기 › MIDI 파일...`(`Ctrl+Shift+M`) | |
| `.mod`, `.xm`, `.s3m`, `.it` | `파일 › 열기...` | 불가 | 트래커 모듈(ProTracker, FastTracker 2, Scream Tracker 3, Impulse Tracker). 악기는 샘플과 함께 샘플러 채널이 되고, 곡은 템포 변화와 함께 패턴 클립이 되며, `보기 › 트래커`에서 노트를 편집합니다. 일부: 슬라이드, 비브라토, 아르페지오 같은 효과, 엔벨로프, 울리고 있는 노트의 볼륨 변화는 가져오기 보고서에 나옵니다 |
| `.wav` | 샘플 또는 오디오 클립으로. 큐 포인트와 리전은 클립 위에 깃발로 표시되고, 클립 메뉴의 `파일 마커를 플레이리스트에 복사` 항목으로 곡 마커로 만들 수 있습니다 | `파일 › 내보내기 › Wave 파일...`, 16비트, 24비트, 32비트 부동소수점 | 디더, 템포 정보, 루프 마커, 플레이리스트 마커는 선택 사항입니다 |
| `.mp3` | 샘플 또는 오디오 클립으로 | `파일 › 내보내기 › MP3 파일...` | 고정 비트레이트 또는 가변 비트레이트(VBR, 품질 0~9) |
| `.ogg` | 샘플 또는 오디오 클립으로 | `파일 › 내보내기 › OGG 파일...` | |
| `.flac` | 샘플 또는 오디오 클립으로 | `파일 › 내보내기 › FLAC 파일...`, 압축 0~8 | 어느 단계든 무손실 |
| `.aif`, `.aiff` | 샘플 또는 오디오 클립으로 | `파일 › 내보내기 › AIFF 파일...`, 16비트 또는 24비트 | |
| `.m4a`, `.aac` | 샘플 또는 오디오 클립으로 | `파일 › 내보내기 › M4A 파일...` (`.m4a`) | AAC(`.m4a` 안의 Apple Lossless 포함). Windows와 macOS에서는 시스템 디코더로 열고, Linux에서는 ffmpeg가 설치되어 있으면 ffmpeg로 엽니다(없으면 LYNX SHARE가 설치 방법을 알려 줍니다). 브라우저에는 다른 샘플과 같이 표시됩니다. 내보내기: Windows와 macOS에서는 시스템 인코더를 쓰는 AAC이며 Linux에서는 제공되지 않습니다 |
| `.wv` | 샘플로 | 불가 | FL Studio 팩에 들어 있는 WavPack 샘플 |
| `.opus`, `.webm`, `.weba`, `.mka` | 샘플 또는 오디오 클립으로 | 불가 | Opus(Ogg Opus, `.ogg` 안에 든 것 포함)와 Opus 또는 Vorbis를 담은 WebM / Matroska 오디오. 모든 시스템에서 LYNX SHARE가 직접 읽습니다(ffmpeg 불필요). 비디오 트랙이 있는 `.webm`이나 `.mkv`는 대신 비디오로 열립니다 |
| `.sf2`, `.sf3` | LYNX Soundfont로 재생. 프리셋은 DirectWave 프로그램으로도 열립니다: 브라우저의 `DirectWave에서 열기` 또는 `선택한 DirectWave로 보내기`, 또는 DirectWave의 `프로그램 / 뱅크 열기...` | 불가 | SoundFont. DirectWave 프로그램으로 열면 존, 루프, 튜닝, 볼륨 엔벨로프, 필터, 모듈레이션 엔벨로프, 비브라토가 DirectWave의 컨트롤에 매핑됩니다 |
| `.sfz` | 브라우저에서 더블 클릭, 채널 랙에 드롭, 또는 DirectWave의 `프로그램 / 뱅크 열기...` | 불가 | 파일이 지정한 샘플을 포함한 SFZ 악기(LYNX Soundfont가 재생) |
| `.dwp`, `.dwb` | 브라우저에서 더블 클릭, 채널 랙에 드롭, 또는 DirectWave의 `프로그램 / 뱅크 열기...` | DirectWave의 프로그램과 뱅크 저장 | DirectWave 프로그램과 뱅크. 샘플은 DirectWave가 찾는 위치에서 찾습니다 |
| `.gig` | DirectWave 채널로 | 불가 | GigaStudio 악기: 벨로시티 레이어, 라운드 로빈, 릴리스 트리거 샘플, 키스위치, 루프, 튜닝, 앰프 엔벨로프, 압축 샘플. 필터, LFO, 크로스페이드는 가져오기 보고서에 목록으로 나옵니다 |
| `.nki` | DirectWave 채널로, 또는 DirectWave의 `프로그램 / 뱅크 열기...`로 | 불가 | 보호되지 않은 Kontakt 악기(Kontakt 1~8): 존, 루프, 튜닝, 라운드 로빈, 릴리스 트리거 그룹과 키스위치 그룹. 스크립트가 있는 악기는 샘플과 매핑을 가져옵니다. 보호된 라이브러리는 거부되며 절대 복호화하지 않습니다. 이런 라이브러리에는 Kontakt를 플러그인으로 불러오세요 |
| `.exs` | 브라우저에서 더블 클릭, 채널 랙에 드롭, 또는 DirectWave의 `프로그램 / 뱅크 열기...` | 불가 | Logic의 EXS24 / Sampler 악기 |
| `.dspreset` | 브라우저에서 더블 클릭, 채널 랙에 드롭, 또는 DirectWave의 `프로그램 / 뱅크 열기...` | 불가 | Decent Sampler 프리셋 |
| `.ncw` | 샘플 또는 오디오 클립으로 | 불가 | Kontakt의 압축 샘플 |
| `.fst` | 브라우저에서 | 불가 | FL Studio 기본 플러그인의 프리셋. LYNX SHARE에 엔진이 있는 플러그인만 해당 |
| `.fsc` | 피아노 롤과 이벤트 에디터 | 피아노 롤과 이벤트 에디터 | FL Studio 스코어 및 오토메이션 파일 |
| `.agr` | Groove Pool의 `그루브 파일 가져오기...` | 불가 | Ableton Live 그루브 파일: 템플릿의 노트 타이밍과 악센트, Base, Quantize, Timing, Random, Velocity. Live 세트 자체의 Groove Pool은 `.als`와 함께 들어옵니다 |
| `.scr` | 타이핑 키보드 메뉴의 `레이아웃` 아래에 표시되며, FL Studio의 `Typing to piano` 폴더와 LYNX SHARE 자체 폴더에서 가져옵니다 | 불가 | FL Studio 타이핑 키보드 레이아웃. 일부 지원: 키의 노트와 잠긴 키를 읽습니다 |
| `.lynxpreset`, `.fxp`, `.fxb`, `.vstpreset` | 호스팅된 플러그인의 프리셋 메뉴에서 `프리셋 파일 불러오기...` | `프리셋 저장...`와 `프리셋 파일 내보내기...` | 서드파티 플러그인 프리셋. `.fxp`와 `.fxb`는 VST2 플러그인용, `.vstpreset`은 VST3 플러그인용이며, 플러그인이 LYNX SHARE 안에서 실행 중일 때만 쓸 수 있습니다 |
| 비디오 파일 | `파일 › 가져오기 › 비디오 파일...`이 플레이리스트에 비디오를 놓습니다 | 내보내기 창의 `함께 저장` 아래의 `비디오 (MP4)` | 가져오기는 Windows와 macOS에서 시스템 디코더를 쓰고 Linux에서는 FFmpeg이 필요합니다. 내보내기에는 FFmpeg이 필요합니다 |

## 그 밖의 내보내기

| 명령 | 기능 |
|---|---|
| 내보내기 창의 `파일` 옵션 | 스템: 믹서 인서트마다, 채널마다, 또는 악기만 있는 채널마다 파일 하나 |
| 내보내기 창의 `채널` 상자에 있는 `하드웨어 출력, 각 1채널 (LYNX)` | 오디오 장치의 출력마다 채널이 하나씩 있는 파일 하나. 각 인서트는 믹서의 출력 상자에서 보낸 출력의 채널에 들어갑니다(5.1 또는 7.1 베드, 라이브 장비용 스템). WAV 또는 AIFF, FLAC은 8채널까지 |
| `파일 › 내보내기 › 모든 플레이리스트 트랙` | 플레이리스트 트랙마다 파일 하나 |
| `파일 › 내보내기 › 모든 플레이리스트 트랙 그룹` | 트랙 그룹마다 파일 하나 |
| `파일 › 내보내기 › 마스터링...` | 프로젝트를 렌더링하고 라우드니스 목표에 맞춰 마스터링합니다. 컴퓨터 안에서 처리됩니다 |
| `파일 › 내보내기 › 다른 앱용...` | 스템, MIDI 파일, Ableton Live 세트, FL Studio 프로젝트, 믹스다운, README를 담은 폴더 하나. 원하면 zip으로 압축합니다 |
| `파일 › 내보내기 › 프로젝트 본...` | 채널과 이펙트 프리셋, 스코어를 폴더에 씁니다 |

내보내기 창은 곡, 현재 패턴, 플레이리스트 선택 영역을 렌더링합니다.

## 명령줄에서

Windows에서 프로그램은 `LYNX.exe`입니다. macOS와 Linux에서는 `LYNX`입니다.

```
LYNX.exe project.lynx                       open a project (any file File › Open takes)
LYNX.exe --export project.flp out.flac      render the song (wav, flac, ogg, mp3, aif; m4a on Windows and macOS)
LYNX.exe --stems project.flp base.wav       one WAV per mixer insert that has sound
LYNX.exe --export-flp project.lynx out.flp  write an FL Studio project
```

`--export`, `--stems`, `--export-flp`는 입력으로 `.als`도 받습니다.

## 알아 두기

- 30초보다 긴 오디오 파일은 디스크 캐시에서 스트리밍합니다.
- 저장할 때 `.flp`, `.als`, `.flm`, `.dawproject`, `.band`, `.blx`, `.mmp`, `.mmpz`는 절대 쓰지 않습니다. 내보내기 명령이 새 파일을 씁니다.
- `.wv`, `.opus`, `.webm`, `.weba`, `.mka` 파일은 읽기 전용입니다.
- `.zip`은 먼저 폴더에 풀리고, 그 안의 프로젝트가 열립니다.
- Bitwig Studio 자체 `.bwproject` 파일은 열리지 않습니다. Bitwig에서 DAWproject를 내보내 그것을 열고, 되돌아갈 때는 `파일 › 내보내기 › DAWproject (.dawproject)...`를 쓰세요.

## 관련 문서

- [프로젝트 가져오기](/wiki/importing-projects/)
- [내보내기](/wiki/exporting/)
- [명령줄](/wiki/command-line/)
- [FL Studio에서 넘어오기](/wiki/coming-from-fl-studio/)
- [Ableton Live에서 넘어오기](/wiki/coming-from-ableton/)
