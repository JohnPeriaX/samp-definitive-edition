; The texts of the setup: 简体中文
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "SimpChinese"
!define TEXTS_OF ${LANG_SIMPCHINESE}

LangString welcomeTitle ${TEXTS_OF} "samp-de ${VERSION} 安装程序"
LangString welcomeText ${TEXTS_OF} "本程序把 ${GAME} 的 SA-MP 客户端 samp-de 放入游戏文件夹，并安装用来加入服务器的 open.mp launcher。$\r$\n$\r$\n单独启动（从 Steam）时，游戏仍是原来的游戏。$\r$\n$\r$\n继续之前请先关闭游戏，然后点击“下一步”。"
LangString secClient ${TEXTS_OF} "samp-de 客户端"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "游戏文件夹中的客户端：SanAndreas.exe 旁边的 version.dll。"
LangString descLauncher ${TEXTS_OF} "支持 Definitive Edition 的 open.mp launcher：服务器列表、加入服务器、更新客户端。"
LangString dirTop ${TEXTS_OF} "请选择 ${GAME} 的文件夹（其中有 Gameface 文件夹）。如果是 Steam 上的游戏，安装程序已经找到了它。"
LangString dirDest ${TEXTS_OF} "游戏文件夹"
LangString noGameHere ${TEXTS_OF} "此文件夹中没有游戏：找不到 Gameface\Binaries\Win64\SanAndreas.exe。$\r$\n$\r$\n请选择 ${GAME} 的文件夹。"
LangString unknownBuild ${TEXTS_OF} "这个版本的游戏没有与 samp-de ${VERSION} 一起测试过：客户端可能无法运行（例如游戏更新之后）。$\r$\n$\r$\n仍要安装吗？"
LangString gameRunning ${TEXTS_OF} "游戏正在运行。请关闭 ${GAME}，然后点击“重试”。"
LangString cannotWrite ${TEXTS_OF} "无法写入游戏文件夹：$\r$\n$GameWin64$\r$\n$\r$\n请以管理员身份运行安装程序。"
LangString keptOther ${TEXTS_OF} "游戏文件夹中有另一个 version.dll（属于其他模组）。它会保留为 ${KEPT_DLL}，卸载 samp-de 后会恢复。"
LangString cannotKeep ${TEXTS_OF} "无法保留其他模组的 version.dll。没有做任何更改。"
LangString damagedSetup ${TEXTS_OF} "此安装程序已损坏：其中的客户端不匹配。请重新下载。"
LangString inUse ${TEXTS_OF} "游戏文件夹中的 version.dll 正在使用。请关闭游戏和占用它的程序，然后重新运行安装程序。"
LangString verifyFailed ${TEXTS_OF} "无法把客户端写入游戏文件夹：复制后文件不见了或内容不同。多数情况下是杀毒软件造成的：请把游戏文件夹加入排除项，然后重新运行安装程序。"
LangString launcherFailed ${TEXTS_OF} "open.mp launcher 没有安装成功（代码 $0）。客户端已安装；启动器可以以后再装。"
LangString detailGame ${TEXTS_OF} "游戏文件夹："
LangString detailBuild ${TEXTS_OF} "游戏版本："
LangString buildKnown ${TEXTS_OF} "已知版本 (Steam)"
LangString buildOther ${TEXTS_OF} "未测试"
LangString detailKeep ${TEXTS_OF} "其他模组的 version.dll 保留为 ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "正在更新 samp-de 客户端"
LangString detailVerified ${TEXTS_OF} "客户端已写入并通过检查（SHA-256 一致）。"
LangString detailLauncher ${TEXTS_OF} "正在安装 open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher 已安装："
LangString runLauncher ${TEXTS_OF} "启动 open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} 已安装。$\r$\n$\r$\n请从 open.mp launcher 加入服务器。如果其中选择的是经典版 GTA：设置 → 默认游戏 → GTA: San Andreas - The Definitive Edition。$\r$\n$\r$\n客户端的新版本由启动器自动安装。"
LangString needWin10x64 ${TEXTS_OF} "需要 64 位的 Windows 10 或 11。"
LangString alreadyRunning ${TEXTS_OF} "samp-de 安装程序已在运行。"
LangString displayName ${TEXTS_OF} "samp-de (SA-MP for ${GAME})"
LangString unRemoved ${TEXTS_OF} "samp-de 客户端已从游戏文件夹中移除。它的设置和日志（samp-de.ini、samp-de*.log）会保留。"
LangString unRestored ${TEXTS_OF} "其他模组的 version.dll 已恢复原位。"

!undef TEXTS_OF
