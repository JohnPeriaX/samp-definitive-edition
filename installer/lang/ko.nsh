; The texts of the setup: 한국어
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Korean"
!define TEXTS_OF ${LANG_KOREAN}

LangString welcomeTitle ${TEXTS_OF} "samp-de ${VERSION} 설치"
LangString welcomeText ${TEXTS_OF} "${GAME}용 SA-MP 클라이언트 samp-de를 게임 폴더에 넣고, 서버에 접속할 때 쓰는 open.mp launcher를 설치합니다.$\r$\n$\r$\n게임만 따로 (Steam에서) 실행하면 원래 게임 그대로입니다.$\r$\n$\r$\n계속하기 전에 게임을 종료하고 $\"다음$\"을 클릭하세요."
LangString secClient ${TEXTS_OF} "samp-de 클라이언트"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "게임 폴더에 들어가는 클라이언트: SanAndreas.exe 옆의 version.dll."
LangString descLauncher ${TEXTS_OF} "Definitive Edition을 지원하는 open.mp launcher: 서버 목록, 접속, 클라이언트 업데이트."
LangString dirTop ${TEXTS_OF} "${GAME} 폴더(Gameface 폴더가 있는 곳)를 선택하세요. Steam 게임이라면 이미 찾아 두었습니다."
LangString dirDest ${TEXTS_OF} "게임 폴더"
LangString noGameHere ${TEXTS_OF} "이 폴더에 게임이 없습니다: Gameface\Binaries\Win64\SanAndreas.exe가 없습니다.$\r$\n$\r$\n${GAME} 폴더를 선택하세요."
LangString unknownBuild ${TEXTS_OF} "이 게임 버전은 samp-de ${VERSION}에서 시험해 보지 않았습니다. 클라이언트가 작동하지 않을 수 있습니다(예: 게임 업데이트 후).$\r$\n$\r$\n그래도 설치할까요?"
LangString gameRunning ${TEXTS_OF} "게임이 실행 중입니다. ${GAME}을(를) 종료하고 $\"다시 시도$\"를 클릭하세요."
LangString cannotWrite ${TEXTS_OF} "게임 폴더에 쓸 수 없습니다:$\r$\n$GameWin64$\r$\n$\r$\n설치 프로그램을 관리자 권한으로 실행하세요."
LangString keptOther ${TEXTS_OF} "게임 폴더에 다른 version.dll(다른 모드의 것)이 있었습니다. ${KEPT_DLL}(으)로 보관되며, samp-de를 제거하면 되돌아옵니다."
LangString cannotKeep ${TEXTS_OF} "다른 모드의 version.dll을 보관하지 못했습니다. 변경된 것은 없습니다."
LangString damagedSetup ${TEXTS_OF} "이 설치 프로그램이 손상되었습니다: 안에 든 클라이언트가 일치하지 않습니다. 다시 다운로드하세요."
LangString inUse ${TEXTS_OF} "게임 폴더의 version.dll이 사용 중입니다. 게임과 이 파일을 쓰는 프로그램을 종료한 뒤 설치를 다시 실행하세요."
LangString verifyFailed ${TEXTS_OF} "클라이언트를 게임 폴더에 쓰지 못했습니다: 복사한 뒤 파일이 없거나 다릅니다. 대부분 백신 프로그램 때문입니다. 게임 폴더를 예외로 추가하고 설치를 다시 실행하세요."
LangString launcherFailed ${TEXTS_OF} "open.mp launcher가 설치되지 않았습니다(코드 $0). 클라이언트는 설치되었으며, 런처는 나중에 설치할 수 있습니다."
LangString detailGame ${TEXTS_OF} "게임 폴더:"
LangString detailBuild ${TEXTS_OF} "게임 버전:"
LangString buildKnown ${TEXTS_OF} "확인된 버전 (Steam)"
LangString buildOther ${TEXTS_OF} "시험하지 않은 버전"
LangString detailKeep ${TEXTS_OF} "다른 모드의 version.dll을 ${KEPT_DLL}(으)로 보관하는 중"
LangString detailUpdate ${TEXTS_OF} "samp-de 클라이언트 업데이트 중"
LangString detailVerified ${TEXTS_OF} "클라이언트를 쓰고 확인했습니다(SHA-256 일치)."
LangString detailLauncher ${TEXTS_OF} "open.mp launcher 설치 중..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher가 설치되었습니다:"
LangString runLauncher ${TEXTS_OF} "open.mp launcher 실행"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION}이(가) 설치되었습니다.$\r$\n$\r$\n서버에는 open.mp launcher로 접속하세요. 런처에 클래식 GTA가 선택되어 있다면: 설정 → 기본 게임 → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\n새 클라이언트 버전은 런처가 알아서 설치합니다."
LangString needWin10x64 ${TEXTS_OF} "64비트 Windows 10 또는 11이 필요합니다."
LangString alreadyRunning ${TEXTS_OF} "samp-de 설치가 이미 실행 중입니다."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP for ${GAME})"
LangString unRemoved ${TEXTS_OF} "samp-de 클라이언트를 게임 폴더에서 제거했습니다. 설정과 로그(samp-de.ini, samp-de*.log)는 남아 있습니다."
LangString unRestored ${TEXTS_OF} "다른 모드의 version.dll을 원래 자리로 되돌렸습니다."

!undef TEXTS_OF
