; The texts of the setup: English
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "English"
!define TEXTS_OF ${LANG_ENGLISH}

LangString welcomeTitle ${TEXTS_OF} "samp-de ${VERSION} setup"
LangString welcomeText ${TEXTS_OF} "This puts samp-de, the SA-MP client for ${GAME}, into the game's folder, and installs the open.mp launcher you join servers with.$\r$\n$\r$\nStarted by itself (from Steam) the game stays the plain game.$\r$\n$\r$\nClose the game before you go on, then click Next."
LangString secClient ${TEXTS_OF} "samp-de client"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "The client in the game's folder: version.dll beside SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "The open.mp launcher with the Definitive Edition: server list, joining, client updates."
LangString dirTop ${TEXTS_OF} "Choose the folder of ${GAME} (the one with the Gameface folder). With the game in Steam, setup has found it already."
LangString dirDest ${TEXTS_OF} "Game folder"
LangString noGameHere ${TEXTS_OF} "The game is not in this folder: there is no Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nChoose the folder of ${GAME}."
LangString unknownBuild ${TEXTS_OF} "This build of the game was not tried with samp-de ${VERSION}: the client may not work with it (after an update of the game, say).$\r$\n$\r$\nInstall anyway?"
LangString gameRunning ${TEXTS_OF} "The game is running. Close ${GAME} and click Retry."
LangString cannotWrite ${TEXTS_OF} "The game's folder cannot be written to:$\r$\n$GameWin64$\r$\n$\r$\nRun setup as administrator."
LangString keptOther ${TEXTS_OF} "The game's folder had another version.dll (another mod's). It is kept as ${KEPT_DLL} and comes back if samp-de is removed."
LangString cannotKeep ${TEXTS_OF} "Another mod's version.dll could not be kept. Nothing was changed."
LangString damagedSetup ${TEXTS_OF} "This setup is damaged: the client in it does not match. Download it again."
LangString inUse ${TEXTS_OF} "version.dll in the game's folder is in use. Close the game and whatever holds it, then run setup again."
LangString verifyFailed ${TEXTS_OF} "The client could not be written into the game's folder: after copying, the file is gone or different. Most often an antivirus took it: exclude the game's folder and run setup again."
LangString launcherFailed ${TEXTS_OF} "The open.mp launcher did not install (code $0). The client is installed; the launcher can be installed later."
LangString detailGame ${TEXTS_OF} "Game folder:"
LangString detailBuild ${TEXTS_OF} "Game build:"
LangString buildKnown ${TEXTS_OF} "a known one (Steam)"
LangString buildOther ${TEXTS_OF} "not tried"
LangString detailKeep ${TEXTS_OF} "Keeping another mod's version.dll as ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Updating the samp-de client"
LangString detailVerified ${TEXTS_OF} "The client is written and checked (SHA-256 matches)."
LangString detailLauncher ${TEXTS_OF} "Installing the open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "The open.mp launcher is installed:"
LangString runLauncher ${TEXTS_OF} "Start the open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} is installed.$\r$\n$\r$\nJoin servers from the open.mp launcher. If it has the classic GTA chosen: Settings → Default game → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nThe launcher installs new versions of the client by itself."
LangString needWin10x64 ${TEXTS_OF} "64-bit Windows 10 or 11 is needed."
LangString alreadyRunning ${TEXTS_OF} "samp-de setup is running already."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP for ${GAME})"
LangString unRemoved ${TEXTS_OF} "The samp-de client is gone from the game's folder. Its settings and logs (samp-de.ini, samp-de*.log) stay."
LangString unRestored ${TEXTS_OF} "Another mod's version.dll is back in place."

!undef TEXTS_OF
