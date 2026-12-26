; The texts of the setup: Srpski
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "SerbianLatin"
!define TEXTS_OF ${LANG_SERBIANLATIN}

LangString welcomeTitle ${TEXTS_OF} "Instalacija samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Ovaj program stavlja samp-de, SA-MP klijent za ${GAME}, u fasciklu igre i instalira open.mp launcher kojim se ulazi na servere.$\r$\n$\r$\nPokrenuta sama (iz Steama) igra ostaje obična igra.$\r$\n$\r$\nZatvori igru pre nego što nastaviš, pa klikni na „Napred”."
LangString secClient ${TEXTS_OF} "samp-de klijent"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "Klijent u fascikli igre: version.dll pored SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "open.mp launcher sa Definitive Edition: lista servera, ulazak, ažuriranja klijenta."
LangString dirTop ${TEXTS_OF} "Izaberi fasciklu igre ${GAME} (onu u kojoj je fascikla Gameface). Ako je igra u Steamu, instalacija ju je već našla."
LangString dirDest ${TEXTS_OF} "Fascikla igre"
LangString noGameHere ${TEXTS_OF} "Igra nije u ovoj fascikli: nema Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nIzaberi fasciklu igre ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Ova verzija igre nije isprobana sa samp-de ${VERSION}: klijent možda neće raditi s njom (na primer posle ažuriranja igre).$\r$\n$\r$\nIpak instalirati?"
LangString gameRunning ${TEXTS_OF} "Igra je pokrenuta. Zatvori ${GAME} i klikni na „Pokušaj ponovo”."
LangString cannotWrite ${TEXTS_OF} "U fasciklu igre ne može da se upisuje:$\r$\n$GameWin64$\r$\n$\r$\nPokreni instalaciju kao administrator."
LangString keptOther ${TEXTS_OF} "U fascikli igre bio je drugi version.dll (od drugog moda). Čuva se kao ${KEPT_DLL} i vraća se kada se samp-de ukloni."
LangString cannotKeep ${TEXTS_OF} "version.dll drugog moda nije mogao da se sačuva. Ništa nije promenjeno."
LangString damagedSetup ${TEXTS_OF} "Ova instalacija je oštećena: klijent u njoj se ne slaže. Preuzmi je ponovo."
LangString inUse ${TEXTS_OF} "version.dll u fascikli igre je u upotrebi. Zatvori igru i sve što ga drži, pa ponovo pokreni instalaciju."
LangString verifyFailed ${TEXTS_OF} "Klijent nije mogao da se upiše u fasciklu igre: posle kopiranja datoteke nema ili je drugačija. Najčešće ju je uzeo antivirus: izuzmi fasciklu igre i ponovo pokreni instalaciju."
LangString launcherFailed ${TEXTS_OF} "open.mp launcher nije instaliran (kod $0). Klijent je instaliran; launcher može da se instalira kasnije."
LangString detailGame ${TEXTS_OF} "Fascikla igre:"
LangString detailBuild ${TEXTS_OF} "Verzija igre:"
LangString buildKnown ${TEXTS_OF} "poznata (Steam)"
LangString buildOther ${TEXTS_OF} "nije isprobana"
LangString detailKeep ${TEXTS_OF} "version.dll drugog moda čuva se kao ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Ažuriranje samp-de klijenta"
LangString detailVerified ${TEXTS_OF} "Klijent je upisan i proveren (SHA-256 se slaže)."
LangString detailLauncher ${TEXTS_OF} "Instaliranje open.mp launchera..."
LangString detailLauncherDone ${TEXTS_OF} "open.mp launcher je instaliran:"
LangString runLauncher ${TEXTS_OF} "Pokreni open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} je instaliran.$\r$\n$\r$\nNa servere ulazi iz open.mp launchera. Ako je u njemu izabran klasični GTA: Подешавања → Подразумевана игра → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nNove verzije klijenta launcher instalira sam."
LangString needWin10x64 ${TEXTS_OF} "Potreban je 64-bitni Windows 10 ili 11."
LangString alreadyRunning ${TEXTS_OF} "Instalacija samp-de je već pokrenuta."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP za ${GAME})"
LangString unRemoved ${TEXTS_OF} "Klijent samp-de je uklonjen iz fascikle igre. Njegova podešavanja i logovi (samp-de.ini, samp-de*.log) ostaju."
LangString unRestored ${TEXTS_OF} "version.dll drugog moda je ponovo na svom mestu."

!undef TEXTS_OF
