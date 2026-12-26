; The texts of the setup: Deutsch
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "German"
!define TEXTS_OF ${LANG_GERMAN}

LangString welcomeTitle ${TEXTS_OF} "Setup von samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Dieses Programm legt samp-de, den SA-MP-Client für ${GAME}, in den Ordner des Spiels und installiert den open.mp Launcher, mit dem du Servern beitrittst.$\r$\n$\r$\nFür sich gestartet (aus Steam) bleibt das Spiel das normale Spiel.$\r$\n$\r$\nSchließe das Spiel, bevor du fortfährst, und klicke dann auf „Weiter“."
LangString secClient ${TEXTS_OF} "samp-de-Client"
LangString secLauncher ${TEXTS_OF} "open.mp Launcher"
LangString descClient ${TEXTS_OF} "Der Client im Spielordner: version.dll neben SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "Der open.mp Launcher mit der Definitive Edition: Serverliste, Beitreten, Updates des Clients."
LangString dirTop ${TEXTS_OF} "Wähle den Ordner von ${GAME} (den mit dem Ordner Gameface). Liegt das Spiel in Steam, hat das Setup ihn schon gefunden."
LangString dirDest ${TEXTS_OF} "Spielordner"
LangString noGameHere ${TEXTS_OF} "In diesem Ordner ist das Spiel nicht: Es gibt kein Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nWähle den Ordner von ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Diese Version des Spiels wurde mit samp-de ${VERSION} nicht ausprobiert: Der Client funktioniert damit vielleicht nicht (etwa nach einem Update des Spiels).$\r$\n$\r$\nTrotzdem installieren?"
LangString gameRunning ${TEXTS_OF} "Das Spiel läuft. Schließe ${GAME} und klicke auf „Wiederholen“."
LangString cannotWrite ${TEXTS_OF} "In den Spielordner kann nicht geschrieben werden:$\r$\n$GameWin64$\r$\n$\r$\nStarte das Setup als Administrator."
LangString keptOther ${TEXTS_OF} "Im Spielordner lag eine andere version.dll (von einer anderen Mod). Sie bleibt als ${KEPT_DLL} erhalten und kommt zurück, wenn samp-de entfernt wird."
LangString cannotKeep ${TEXTS_OF} "Die version.dll einer anderen Mod konnte nicht aufbewahrt werden. Es wurde nichts verändert."
LangString damagedSetup ${TEXTS_OF} "Dieses Setup ist beschädigt: Der Client darin stimmt nicht. Lade es noch einmal herunter."
LangString inUse ${TEXTS_OF} "Die version.dll im Spielordner wird gerade benutzt. Schließe das Spiel und alles, was sie festhält, und starte das Setup noch einmal."
LangString verifyFailed ${TEXTS_OF} "Der Client konnte nicht in den Spielordner geschrieben werden: Nach dem Kopieren fehlt die Datei oder ist verändert. Meistens war es ein Antivirenprogramm: Nimm den Spielordner davon aus und starte das Setup noch einmal."
LangString launcherFailed ${TEXTS_OF} "Der open.mp Launcher wurde nicht installiert (Code $0). Der Client ist installiert; der Launcher lässt sich später installieren."
LangString detailGame ${TEXTS_OF} "Spielordner:"
LangString detailBuild ${TEXTS_OF} "Version des Spiels:"
LangString buildKnown ${TEXTS_OF} "bekannt (Steam)"
LangString buildOther ${TEXTS_OF} "nicht ausprobiert"
LangString detailKeep ${TEXTS_OF} "Die version.dll einer anderen Mod wird als ${KEPT_DLL} aufbewahrt"
LangString detailUpdate ${TEXTS_OF} "Der samp-de-Client wird aktualisiert"
LangString detailVerified ${TEXTS_OF} "Der Client ist geschrieben und geprüft (SHA-256 stimmt)."
LangString detailLauncher ${TEXTS_OF} "Der open.mp Launcher wird installiert..."
LangString detailLauncherDone ${TEXTS_OF} "Der open.mp Launcher ist installiert:"
LangString runLauncher ${TEXTS_OF} "Den open.mp Launcher starten"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} ist installiert.$\r$\n$\r$\nTritt Servern über den open.mp Launcher bei. Ist dort das klassische GTA gewählt: Einstellungen → Standardspiel → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nNeue Versionen des Clients installiert der Launcher von selbst."
LangString needWin10x64 ${TEXTS_OF} "Benötigt wird Windows 10 oder 11 mit 64 Bit."
LangString alreadyRunning ${TEXTS_OF} "Das Setup von samp-de läuft bereits."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP für ${GAME})"
LangString unRemoved ${TEXTS_OF} "Der samp-de-Client ist aus dem Spielordner entfernt. Seine Einstellungen und Logs (samp-de.ini, samp-de*.log) bleiben."
LangString unRestored ${TEXTS_OF} "Die version.dll einer anderen Mod ist wieder an ihrem Platz."

!undef TEXTS_OF
