; The texts of the setup: Lietuvių
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Lithuanian"
!define TEXTS_OF ${LANG_LITHUANIAN}

LangString welcomeTitle ${TEXTS_OF} "samp-de ${VERSION} diegimas"
LangString welcomeText ${TEXTS_OF} "Ši programa įkelia samp-de, SA-MP klientą žaidimui ${GAME}, į žaidimo aplanką ir įdiegia open.mp launcher, per kurį jungiamasi prie serverių.$\r$\n$\r$\nPaleistas atskirai (iš Steam) žaidimas lieka įprastas žaidimas.$\r$\n$\r$\nPrieš tęsdami uždarykite žaidimą ir spustelėkite „Toliau“."
LangString secClient ${TEXTS_OF} "samp-de klientas"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "Klientas žaidimo aplanke: version.dll šalia SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "open.mp launcher su Definitive Edition: serverių sąrašas, prisijungimas, kliento atnaujinimai."
LangString dirTop ${TEXTS_OF} "Pasirinkite ${GAME} aplanką (tą, kuriame yra aplankas Gameface). Jei žaidimas yra Steam, diegimo programa jį jau rado."
LangString dirDest ${TEXTS_OF} "Žaidimo aplankas"
LangString noGameHere ${TEXTS_OF} "Šiame aplanke žaidimo nėra: nėra Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nPasirinkite ${GAME} aplanką."
LangString unknownBuild ${TEXTS_OF} "Ši žaidimo versija su samp-de ${VERSION} neišbandyta: klientas su ja gali neveikti (pavyzdžiui, po žaidimo atnaujinimo).$\r$\n$\r$\nVis tiek įdiegti?"
LangString gameRunning ${TEXTS_OF} "Žaidimas paleistas. Uždarykite ${GAME} ir spustelėkite „Kartoti“."
LangString cannotWrite ${TEXTS_OF} "Į žaidimo aplanką negalima rašyti:$\r$\n$GameWin64$\r$\n$\r$\nPaleiskite diegimo programą administratoriaus teisėmis."
LangString keptOther ${TEXTS_OF} "Žaidimo aplanke buvo kita version.dll (kitos modifikacijos). Ji išsaugota kaip ${KEPT_DLL} ir sugrįš, kai samp-de bus pašalintas."
LangString cannotKeep ${TEXTS_OF} "Nepavyko išsaugoti kitos modifikacijos version.dll. Niekas nepakeista."
LangString damagedSetup ${TEXTS_OF} "Ši diegimo programa sugadinta: joje esantis klientas nesutampa. Atsisiųskite ją iš naujo."
LangString inUse ${TEXTS_OF} "Žaidimo aplanke esanti version.dll naudojama. Uždarykite žaidimą ir viską, kas ją laiko, ir paleiskite diegimo programą iš naujo."
LangString verifyFailed ${TEXTS_OF} "Nepavyko įrašyti kliento į žaidimo aplanką: nukopijavus failo nėra arba jis kitoks. Dažniausiai jį paima antivirusinė programa: įtraukite žaidimo aplanką į išimtis ir paleiskite diegimo programą iš naujo."
LangString launcherFailed ${TEXTS_OF} "open.mp launcher neįdiegtas (kodas $0). Klientas įdiegtas; launcherį galima įdiegti vėliau."
LangString detailGame ${TEXTS_OF} "Žaidimo aplankas:"
LangString detailBuild ${TEXTS_OF} "Žaidimo versija:"
LangString buildKnown ${TEXTS_OF} "žinoma (Steam)"
LangString buildOther ${TEXTS_OF} "neišbandyta"
LangString detailKeep ${TEXTS_OF} "Kitos modifikacijos version.dll išsaugoma kaip ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Atnaujinamas samp-de klientas"
LangString detailVerified ${TEXTS_OF} "Klientas įrašytas ir patikrintas (SHA-256 sutampa)."
LangString detailLauncher ${TEXTS_OF} "Diegiamas open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher įdiegtas:"
LangString runLauncher ${TEXTS_OF} "Paleisti open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} įdiegtas.$\r$\n$\r$\nPrie serverių junkitės per open.mp launcher. Jei jame pasirinktas klasikinis GTA: Nustatymai → Numatytasis žaidimas → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nNaujas kliento versijas launcheris įdiegia pats."
LangString needWin10x64 ${TEXTS_OF} "Reikia 64 bitų Windows 10 arba 11."
LangString alreadyRunning ${TEXTS_OF} "samp-de diegimo programa jau paleista."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP žaidimui ${GAME})"
LangString unRemoved ${TEXTS_OF} "samp-de klientas pašalintas iš žaidimo aplanko. Jo nustatymai ir žurnalai (samp-de.ini, samp-de*.log) lieka."
LangString unRestored ${TEXTS_OF} "Kitos modifikacijos version.dll vėl savo vietoje."

!undef TEXTS_OF
