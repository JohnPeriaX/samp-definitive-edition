; The texts of the setup: 日本語
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Japanese"
!define TEXTS_OF ${LANG_JAPANESE}

LangString welcomeTitle ${TEXTS_OF} "samp-de ${VERSION} セットアップ"
LangString welcomeText ${TEXTS_OF} "${GAME} 用の SA-MP クライアント samp-de をゲームのフォルダーに入れ、サーバーに参加するための open.mp launcher をインストールします。$\r$\n$\r$\n単独で（Steam から）起動した場合、ゲームは通常のままです。$\r$\n$\r$\n続ける前にゲームを終了し、「次へ」をクリックしてください。"
LangString secClient ${TEXTS_OF} "samp-de クライアント"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "ゲームのフォルダーに入るクライアント: SanAndreas.exe の隣の version.dll。"
LangString descLauncher ${TEXTS_OF} "Definitive Edition に対応した open.mp launcher: サーバー一覧、参加、クライアントの更新。"
LangString dirTop ${TEXTS_OF} "${GAME} のフォルダー（Gameface フォルダーがある場所）を選んでください。Steam のゲームなら、すでに見つかっています。"
LangString dirDest ${TEXTS_OF} "ゲームのフォルダー"
LangString noGameHere ${TEXTS_OF} "このフォルダーにゲームがありません: Gameface\Binaries\Win64\SanAndreas.exe が見つかりません。$\r$\n$\r$\n${GAME} のフォルダーを選んでください。"
LangString unknownBuild ${TEXTS_OF} "このゲームのバージョンは samp-de ${VERSION} で試されていません。クライアントが動かない可能性があります（ゲームの更新後など）。$\r$\n$\r$\nそれでもインストールしますか？"
LangString gameRunning ${TEXTS_OF} "ゲームが起動しています。${GAME} を終了して「再試行」をクリックしてください。"
LangString cannotWrite ${TEXTS_OF} "ゲームのフォルダーに書き込めません:$\r$\n$GameWin64$\r$\n$\r$\nセットアップを管理者として実行してください。"
LangString keptOther ${TEXTS_OF} "ゲームのフォルダーに別の version.dll（ほかの MOD のもの）がありました。${KEPT_DLL} として保存され、samp-de を削除すると元に戻ります。"
LangString cannotKeep ${TEXTS_OF} "ほかの MOD の version.dll を保存できませんでした。何も変更していません。"
LangString damagedSetup ${TEXTS_OF} "このセットアップは壊れています: 中のクライアントが一致しません。もう一度ダウンロードしてください。"
LangString inUse ${TEXTS_OF} "ゲームのフォルダーの version.dll は使用中です。ゲームと、それを使っているものを終了してから、もう一度セットアップを実行してください。"
LangString verifyFailed ${TEXTS_OF} "クライアントをゲームのフォルダーに書き込めませんでした: コピー後のファイルがないか、内容が違います。多くの場合はウイルス対策ソフトが原因です。ゲームのフォルダーを除外して、もう一度セットアップを実行してください。"
LangString launcherFailed ${TEXTS_OF} "open.mp launcher をインストールできませんでした（コード $0）。クライアントはインストール済みです。ランチャーは後からインストールできます。"
LangString detailGame ${TEXTS_OF} "ゲームのフォルダー:"
LangString detailBuild ${TEXTS_OF} "ゲームのバージョン:"
LangString buildKnown ${TEXTS_OF} "確認済み (Steam)"
LangString buildOther ${TEXTS_OF} "未確認"
LangString detailKeep ${TEXTS_OF} "ほかの MOD の version.dll を ${KEPT_DLL} として保存しています"
LangString detailUpdate ${TEXTS_OF} "samp-de クライアントを更新しています"
LangString detailVerified ${TEXTS_OF} "クライアントを書き込み、確認しました（SHA-256 が一致）。"
LangString detailLauncher ${TEXTS_OF} "open.mp launcher をインストールしています..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher をインストールしました:"
LangString runLauncher ${TEXTS_OF} "open.mp launcher を起動する"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} をインストールしました。$\r$\n$\r$\nサーバーには open.mp launcher から参加してください。クラシック版の GTA が選ばれている場合: Settings → Default game → GTA: San Andreas - The Definitive Edition。$\r$\n$\r$\nクライアントの新しいバージョンは、ランチャーが自動でインストールします。"
LangString needWin10x64 ${TEXTS_OF} "64 ビット版の Windows 10 または 11 が必要です。"
LangString alreadyRunning ${TEXTS_OF} "samp-de のセットアップはすでに実行中です。"
LangString displayName ${TEXTS_OF} "samp-de (SA-MP for ${GAME})"
LangString unRemoved ${TEXTS_OF} "samp-de クライアントをゲームのフォルダーから削除しました。設定とログ (samp-de.ini, samp-de*.log) は残ります。"
LangString unRestored ${TEXTS_OF} "ほかの MOD の version.dll を元に戻しました。"

!undef TEXTS_OF
