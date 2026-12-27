; The texts of the setup: Italiano
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Italian"
!define TEXTS_OF ${LANG_ITALIAN}

LangString welcomeTitle ${TEXTS_OF} "Installazione di samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Questo programma mette samp-de, il client SA-MP per ${GAME}, nella cartella del gioco e installa l'open.mp launcher, con cui entri nei server.$\r$\n$\r$\nAvviato da solo (da Steam) il gioco resta il gioco normale.$\r$\n$\r$\nChiudi il gioco prima di continuare, poi fai clic su $\"Avanti$\"."
LangString secClient ${TEXTS_OF} "Client samp-de"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "Il client nella cartella del gioco: version.dll accanto a SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "L'open.mp launcher con la Definitive Edition: elenco dei server, accesso, aggiornamenti del client."
LangString dirTop ${TEXTS_OF} "Scegli la cartella di ${GAME} (quella che contiene la cartella Gameface). Se il gioco è in Steam, l'installazione l'ha già trovata."
LangString dirDest ${TEXTS_OF} "Cartella del gioco"
LangString noGameHere ${TEXTS_OF} "In questa cartella il gioco non c'è: manca Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nScegli la cartella di ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Questa versione del gioco non è stata provata con samp-de ${VERSION}: il client potrebbe non funzionare (per esempio dopo un aggiornamento del gioco).$\r$\n$\r$\nInstallare lo stesso?"
LangString gameRunning ${TEXTS_OF} "Il gioco è in esecuzione. Chiudi ${GAME} e fai clic su $\"Riprova$\"."
LangString cannotWrite ${TEXTS_OF} "Impossibile scrivere nella cartella del gioco:$\r$\n$GameWin64$\r$\n$\r$\nAvvia l'installazione come amministratore."
LangString keptOther ${TEXTS_OF} "Nella cartella del gioco c'era un'altra version.dll (di un'altra mod). Viene conservata come ${KEPT_DLL} e torna al suo posto se samp-de viene rimosso."
LangString cannotKeep ${TEXTS_OF} "Non è stato possibile conservare la version.dll di un'altra mod. Non è stato modificato nulla."
LangString damagedSetup ${TEXTS_OF} "Questo programma di installazione è danneggiato: il client che contiene non corrisponde. Scaricalo di nuovo."
LangString inUse ${TEXTS_OF} "La version.dll nella cartella del gioco è in uso. Chiudi il gioco e tutto ciò che la tiene occupata, poi riavvia l'installazione."
LangString verifyFailed ${TEXTS_OF} "Non è stato possibile scrivere il client nella cartella del gioco: dopo la copia il file manca o è diverso. Di solito è stato un antivirus: escludi la cartella del gioco e riavvia l'installazione."
LangString launcherFailed ${TEXTS_OF} "L'open.mp launcher non è stato installato (codice $0). Il client è installato; il launcher si può installare più tardi."
LangString detailGame ${TEXTS_OF} "Cartella del gioco:"
LangString detailBuild ${TEXTS_OF} "Versione del gioco:"
LangString buildKnown ${TEXTS_OF} "conosciuta (Steam)"
LangString buildOther ${TEXTS_OF} "non provata"
LangString detailKeep ${TEXTS_OF} "La version.dll di un'altra mod viene conservata come ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Aggiornamento del client samp-de"
LangString detailVerified ${TEXTS_OF} "Il client è stato scritto e controllato (SHA-256 corretto)."
LangString detailLauncher ${TEXTS_OF} "Installazione dell'open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "L'open.mp launcher è installato:"
LangString runLauncher ${TEXTS_OF} "Avvia l'open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} è installato.$\r$\n$\r$\nEntra nei server dall'open.mp launcher. Se lì è scelto il GTA classico: Impostazioni → Gioco predefinito → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nIl launcher installa da solo le nuove versioni del client."
LangString needWin10x64 ${TEXTS_OF} "Serve Windows 10 o 11 a 64 bit."
LangString alreadyRunning ${TEXTS_OF} "L'installazione di samp-de è già in esecuzione."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP per ${GAME})"
LangString unRemoved ${TEXTS_OF} "Il client samp-de è stato tolto dalla cartella del gioco. Restano le sue impostazioni e i log (samp-de.ini, samp-de*.log)."
LangString unRestored ${TEXTS_OF} "La version.dll di un'altra mod è di nuovo al suo posto."

!undef TEXTS_OF
