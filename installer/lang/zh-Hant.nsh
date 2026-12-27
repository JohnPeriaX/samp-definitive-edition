; The texts of the setup: 繁體中文
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "TradChinese"
!define TEXTS_OF ${LANG_TRADCHINESE}

LangString welcomeTitle ${TEXTS_OF} "samp-de ${VERSION} 安裝程式"
LangString welcomeText ${TEXTS_OF} "本程式會將 ${GAME} 的 SA-MP 用戶端 samp-de 放入遊戲資料夾，並安裝用來加入伺服器的 open.mp launcher。$\r$\n$\r$\n單獨啟動（從 Steam）時，遊戲仍是原本的遊戲。$\r$\n$\r$\n繼續之前請先關閉遊戲，然後按「下一步」。"
LangString secClient ${TEXTS_OF} "samp-de 用戶端"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "遊戲資料夾中的用戶端：SanAndreas.exe 旁邊的 version.dll。"
LangString descLauncher ${TEXTS_OF} "支援 Definitive Edition 的 open.mp launcher：伺服器清單、加入伺服器、更新用戶端。"
LangString dirTop ${TEXTS_OF} "請選擇 ${GAME} 的資料夾（其中有 Gameface 資料夾）。如果是 Steam 上的遊戲，安裝程式已經找到它了。"
LangString dirDest ${TEXTS_OF} "遊戲資料夾"
LangString noGameHere ${TEXTS_OF} "此資料夾中沒有遊戲：找不到 Gameface\Binaries\Win64\SanAndreas.exe。$\r$\n$\r$\n請選擇 ${GAME} 的資料夾。"
LangString unknownBuild ${TEXTS_OF} "這個版本的遊戲沒有與 samp-de ${VERSION} 一起測試過：用戶端可能無法運作（例如遊戲更新之後）。$\r$\n$\r$\n仍要安裝嗎？"
LangString gameRunning ${TEXTS_OF} "遊戲正在執行。請關閉 ${GAME}，然後按「重試」。"
LangString cannotWrite ${TEXTS_OF} "無法寫入遊戲資料夾：$\r$\n$GameWin64$\r$\n$\r$\n請以系統管理員身分執行安裝程式。"
LangString keptOther ${TEXTS_OF} "遊戲資料夾中有另一個 version.dll（屬於其他模組）。它會保留為 ${KEPT_DLL}，移除 samp-de 後會還原。"
LangString cannotKeep ${TEXTS_OF} "無法保留其他模組的 version.dll。沒有做任何變更。"
LangString damagedSetup ${TEXTS_OF} "此安裝程式已損毀：其中的用戶端不相符。請重新下載。"
LangString inUse ${TEXTS_OF} "遊戲資料夾中的 version.dll 正在使用中。請關閉遊戲和占用它的程式，然後重新執行安裝程式。"
LangString verifyFailed ${TEXTS_OF} "無法將用戶端寫入遊戲資料夾：複製後檔案不見了或內容不同。多半是防毒軟體造成的：請將遊戲資料夾加入排除項目，然後重新執行安裝程式。"
LangString launcherFailed ${TEXTS_OF} "open.mp launcher 沒有安裝成功（代碼 $0）。用戶端已安裝；啟動器可以之後再裝。"
LangString detailGame ${TEXTS_OF} "遊戲資料夾："
LangString detailBuild ${TEXTS_OF} "遊戲版本："
LangString buildKnown ${TEXTS_OF} "已知版本 (Steam)"
LangString buildOther ${TEXTS_OF} "未測試"
LangString detailKeep ${TEXTS_OF} "其他模組的 version.dll 保留為 ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "正在更新 samp-de 用戶端"
LangString detailVerified ${TEXTS_OF} "用戶端已寫入並通過檢查（SHA-256 相符）。"
LangString detailLauncher ${TEXTS_OF} "正在安裝 open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher 已安裝："
LangString runLauncher ${TEXTS_OF} "啟動 open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} 已安裝。$\r$\n$\r$\n請從 open.mp launcher 加入伺服器。如果其中選擇的是經典版 GTA：設置 → 預設遊戲 → GTA: San Andreas - The Definitive Edition。$\r$\n$\r$\n用戶端的新版本由啟動器自動安裝。"
LangString needWin10x64 ${TEXTS_OF} "需要 64 位元的 Windows 10 或 11。"
LangString alreadyRunning ${TEXTS_OF} "samp-de 安裝程式已在執行。"
LangString displayName ${TEXTS_OF} "samp-de (SA-MP for ${GAME})"
LangString unRemoved ${TEXTS_OF} "samp-de 用戶端已從遊戲資料夾移除。它的設定和記錄檔（samp-de.ini、samp-de*.log）會保留。"
LangString unRestored ${TEXTS_OF} "其他模組的 version.dll 已還原。"

!undef TEXTS_OF
