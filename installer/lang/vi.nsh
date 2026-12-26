; The texts of the setup: Tiếng Việt
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Vietnamese"
!define TEXTS_OF ${LANG_VIETNAMESE}

LangString welcomeTitle ${TEXTS_OF} "Cài đặt samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Chương trình này đặt samp-de, client SA-MP cho ${GAME}, vào thư mục game và cài open.mp launcher để bạn vào các máy chủ.$\r$\n$\r$\nKhi tự mở game (từ Steam), game vẫn là game bình thường.$\r$\n$\r$\nHãy đóng game trước khi tiếp tục, rồi nhấn $\"Tiến$\"."
LangString secClient ${TEXTS_OF} "Client samp-de"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "Client trong thư mục game: version.dll cạnh SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "open.mp launcher có Definitive Edition: danh sách máy chủ, vào máy chủ, cập nhật client."
LangString dirTop ${TEXTS_OF} "Hãy chọn thư mục của ${GAME} (thư mục có chứa Gameface). Nếu game ở trong Steam, chương trình đã tìm thấy sẵn."
LangString dirDest ${TEXTS_OF} "Thư mục game"
LangString noGameHere ${TEXTS_OF} "Không có game trong thư mục này: không có Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nHãy chọn thư mục của ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Phiên bản game này chưa được thử với samp-de ${VERSION}: client có thể không chạy (ví dụ sau khi game cập nhật).$\r$\n$\r$\nVẫn cài đặt?"
LangString gameRunning ${TEXTS_OF} "Game đang chạy. Hãy đóng ${GAME} rồi nhấn $\"Thử lại$\"."
LangString cannotWrite ${TEXTS_OF} "Không ghi được vào thư mục game:$\r$\n$GameWin64$\r$\n$\r$\nHãy chạy chương trình cài đặt với quyền quản trị viên."
LangString keptOther ${TEXTS_OF} "Trong thư mục game có một version.dll khác (của mod khác). Tệp đó được giữ lại với tên ${KEPT_DLL} và sẽ trở lại khi gỡ samp-de."
LangString cannotKeep ${TEXTS_OF} "Không giữ lại được version.dll của mod khác. Không có gì bị thay đổi."
LangString damagedSetup ${TEXTS_OF} "Chương trình cài đặt này bị hỏng: client bên trong không khớp. Hãy tải lại."
LangString inUse ${TEXTS_OF} "version.dll trong thư mục game đang được sử dụng. Hãy đóng game và mọi thứ đang giữ tệp này, rồi chạy lại chương trình cài đặt."
LangString verifyFailed ${TEXTS_OF} "Không ghi được client vào thư mục game: sau khi sao chép, tệp bị mất hoặc khác đi. Thường là do phần mềm diệt virus: hãy loại trừ thư mục game rồi chạy lại chương trình cài đặt."
LangString launcherFailed ${TEXTS_OF} "Không cài được open.mp launcher (mã $0). Client đã được cài; launcher có thể cài sau."
LangString detailGame ${TEXTS_OF} "Thư mục game:"
LangString detailBuild ${TEXTS_OF} "Phiên bản game:"
LangString buildKnown ${TEXTS_OF} "đã biết (Steam)"
LangString buildOther ${TEXTS_OF} "chưa thử"
LangString detailKeep ${TEXTS_OF} "Giữ version.dll của mod khác với tên ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Đang cập nhật client samp-de"
LangString detailVerified ${TEXTS_OF} "Client đã được ghi và kiểm tra (SHA-256 khớp)."
LangString detailLauncher ${TEXTS_OF} "Đang cài open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher đã được cài:"
LangString runLauncher ${TEXTS_OF} "Mở open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} đã được cài.$\r$\n$\r$\nHãy vào máy chủ từ open.mp launcher. Nếu ở đó đang chọn GTA bản cũ: Cài đặt → Game mặc định → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nLauncher tự cài các phiên bản mới của client."
LangString needWin10x64 ${TEXTS_OF} "Cần Windows 10 hoặc 11 64-bit."
LangString alreadyRunning ${TEXTS_OF} "Chương trình cài đặt samp-de đang chạy rồi."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP cho ${GAME})"
LangString unRemoved ${TEXTS_OF} "Đã gỡ client samp-de khỏi thư mục game. Cài đặt và nhật ký của nó (samp-de.ini, samp-de*.log) vẫn còn."
LangString unRestored ${TEXTS_OF} "version.dll của mod khác đã trở lại chỗ cũ."

!undef TEXTS_OF
