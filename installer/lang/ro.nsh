; The texts of the setup: Română
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Romanian"
!define TEXTS_OF ${LANG_ROMANIAN}

LangString welcomeTitle ${TEXTS_OF} "Instalarea samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Acest program pune samp-de, clientul SA-MP pentru ${GAME}, în folderul jocului și instalează open.mp launcher, cu care intri pe servere.$\r$\n$\r$\nPornit singur (din Steam), jocul rămâne jocul obișnuit.$\r$\n$\r$\nÎnchide jocul înainte să continui, apoi apasă „Înainte”."
LangString secClient ${TEXTS_OF} "Clientul samp-de"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "Clientul din folderul jocului: version.dll lângă SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "open.mp launcher cu Definitive Edition: lista de servere, intrarea pe servere, actualizările clientului."
LangString dirTop ${TEXTS_OF} "Alege folderul ${GAME} (cel în care se află folderul Gameface). Dacă jocul este în Steam, programul l-a găsit deja."
LangString dirDest ${TEXTS_OF} "Folderul jocului"
LangString noGameHere ${TEXTS_OF} "Jocul nu este în acest folder: lipsește Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nAlege folderul ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Această versiune a jocului nu a fost încercată cu samp-de ${VERSION}: este posibil ca clientul să nu meargă cu ea (de exemplu după o actualizare a jocului).$\r$\n$\r$\nInstalezi totuși?"
LangString gameRunning ${TEXTS_OF} "Jocul rulează. Închide ${GAME} și apasă „Reîncercare”."
LangString cannotWrite ${TEXTS_OF} "Nu se poate scrie în folderul jocului:$\r$\n$GameWin64$\r$\n$\r$\nRulează instalarea ca administrator."
LangString keptOther ${TEXTS_OF} "În folderul jocului era alt version.dll (al altui mod). Este păstrat ca ${KEPT_DLL} și revine dacă samp-de este șters."
LangString cannotKeep ${TEXTS_OF} "version.dll al altui mod nu a putut fi păstrat. Nu s-a schimbat nimic."
LangString damagedSetup ${TEXTS_OF} "Acest program de instalare este deteriorat: clientul din el nu corespunde. Descarcă-l din nou."
LangString inUse ${TEXTS_OF} "version.dll din folderul jocului este folosit. Închide jocul și tot ce îl ține ocupat, apoi rulează din nou instalarea."
LangString verifyFailed ${TEXTS_OF} "Clientul nu a putut fi scris în folderul jocului: după copiere fișierul lipsește sau este diferit. De cele mai multe ori l-a luat un antivirus: exclude folderul jocului și rulează din nou instalarea."
LangString launcherFailed ${TEXTS_OF} "open.mp launcher nu a fost instalat (cod $0). Clientul este instalat; launcherul poate fi instalat mai târziu."
LangString detailGame ${TEXTS_OF} "Folderul jocului:"
LangString detailBuild ${TEXTS_OF} "Versiunea jocului:"
LangString buildKnown ${TEXTS_OF} "cunoscută (Steam)"
LangString buildOther ${TEXTS_OF} "neîncercată"
LangString detailKeep ${TEXTS_OF} "version.dll al altui mod este păstrat ca ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Se actualizează clientul samp-de"
LangString detailVerified ${TEXTS_OF} "Clientul este scris și verificat (SHA-256 corespunde)."
LangString detailLauncher ${TEXTS_OF} "Se instalează open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher este instalat:"
LangString runLauncher ${TEXTS_OF} "Pornește open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} este instalat.$\r$\n$\r$\nIntră pe servere din open.mp launcher. Dacă acolo este ales GTA-ul clasic: Setări → Jocul implicit → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nLauncherul instalează singur versiunile noi ale clientului."
LangString needWin10x64 ${TEXTS_OF} "Este nevoie de Windows 10 sau 11 pe 64 de biți."
LangString alreadyRunning ${TEXTS_OF} "Instalarea samp-de rulează deja."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP pentru ${GAME})"
LangString unRemoved ${TEXTS_OF} "Clientul samp-de a fost scos din folderul jocului. Setările și logurile lui (samp-de.ini, samp-de*.log) rămân."
LangString unRestored ${TEXTS_OF} "version.dll al altui mod este din nou la locul lui."

!undef TEXTS_OF
