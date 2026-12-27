; The texts of the setup: Polski
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Polish"
!define TEXTS_OF ${LANG_POLISH}

LangString welcomeTitle ${TEXTS_OF} "Instalator samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Ten program umieszcza samp-de, klienta SA-MP dla ${GAME}, w folderze gry i instaluje open.mp launcher, którym dołącza się do serwerów.$\r$\n$\r$\nUruchomiona sama (ze Steam) gra pozostaje zwykłą grą.$\r$\n$\r$\nZamknij grę, zanim przejdziesz dalej, i kliknij „Dalej”."
LangString secClient ${TEXTS_OF} "Klient samp-de"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "Klient w folderze gry: version.dll obok SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "open.mp launcher z Definitive Edition: lista serwerów, dołączanie, aktualizacje klienta."
LangString dirTop ${TEXTS_OF} "Wybierz folder gry ${GAME} (ten, w którym jest folder Gameface). Jeśli gra jest w Steam, instalator już go znalazł."
LangString dirDest ${TEXTS_OF} "Folder gry"
LangString noGameHere ${TEXTS_OF} "W tym folderze nie ma gry: brakuje Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nWybierz folder gry ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Tej wersji gry nie wypróbowano z samp-de ${VERSION}: klient może z nią nie działać (na przykład po aktualizacji gry).$\r$\n$\r$\nZainstalować mimo to?"
LangString gameRunning ${TEXTS_OF} "Gra jest uruchomiona. Zamknij ${GAME} i kliknij „Ponów próbę”."
LangString cannotWrite ${TEXTS_OF} "Nie można zapisywać w folderze gry:$\r$\n$GameWin64$\r$\n$\r$\nUruchom instalator jako administrator."
LangString keptOther ${TEXTS_OF} "W folderze gry była inna version.dll (z innego moda). Pozostaje jako ${KEPT_DLL} i wróci, jeśli samp-de zostanie usunięty."
LangString cannotKeep ${TEXTS_OF} "Nie udało się zachować version.dll innego moda. Nic nie zostało zmienione."
LangString damagedSetup ${TEXTS_OF} "Ten instalator jest uszkodzony: klient w środku się nie zgadza. Pobierz go ponownie."
LangString inUse ${TEXTS_OF} "Plik version.dll w folderze gry jest używany. Zamknij grę i wszystko, co go trzyma, a potem uruchom instalator ponownie."
LangString verifyFailed ${TEXTS_OF} "Nie udało się zapisać klienta w folderze gry: po skopiowaniu pliku nie ma albo jest inny. Najczęściej zabiera go antywirus: wyklucz folder gry i uruchom instalator ponownie."
LangString launcherFailed ${TEXTS_OF} "open.mp launcher nie został zainstalowany (kod $0). Klient jest zainstalowany; launcher można zainstalować później."
LangString detailGame ${TEXTS_OF} "Folder gry:"
LangString detailBuild ${TEXTS_OF} "Wersja gry:"
LangString buildKnown ${TEXTS_OF} "znana (Steam)"
LangString buildOther ${TEXTS_OF} "niewypróbowana"
LangString detailKeep ${TEXTS_OF} "version.dll innego moda pozostaje jako ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Aktualizowanie klienta samp-de"
LangString detailVerified ${TEXTS_OF} "Klient jest zapisany i sprawdzony (SHA-256 się zgadza)."
LangString detailLauncher ${TEXTS_OF} "Instalowanie open.mp launchera..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher jest zainstalowany:"
LangString runLauncher ${TEXTS_OF} "Uruchom open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} jest zainstalowany.$\r$\n$\r$\nNa serwery wchodź przez open.mp launcher. Jeśli wybrane jest w nim klasyczne GTA: Ustawienia → Domyślna gra → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nNowe wersje klienta launcher instaluje sam."
LangString needWin10x64 ${TEXTS_OF} "Potrzebny jest 64-bitowy Windows 10 lub 11."
LangString alreadyRunning ${TEXTS_OF} "Instalator samp-de już działa."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP dla ${GAME})"
LangString unRemoved ${TEXTS_OF} "Klient samp-de został usunięty z folderu gry. Jego ustawienia i logi (samp-de.ini, samp-de*.log) pozostają."
LangString unRestored ${TEXTS_OF} "version.dll innego moda wróciła na swoje miejsce."

!undef TEXTS_OF
