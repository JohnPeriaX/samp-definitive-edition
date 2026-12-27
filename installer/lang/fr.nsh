; The texts of the setup: Français
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "French"
!define TEXTS_OF ${LANG_FRENCH}

LangString welcomeTitle ${TEXTS_OF} "Installation de samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Ce programme place samp-de, le client SA-MP pour ${GAME}, dans le dossier du jeu et installe l'open.mp launcher, avec lequel vous rejoignez les serveurs.$\r$\n$\r$\nLancé tout seul (depuis Steam), le jeu reste le jeu normal.$\r$\n$\r$\nFermez le jeu avant de continuer, puis cliquez sur « Suivant »."
LangString secClient ${TEXTS_OF} "Client samp-de"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "Le client dans le dossier du jeu : version.dll à côté de SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "L'open.mp launcher avec la Definitive Edition : liste des serveurs, connexion, mises à jour du client."
LangString dirTop ${TEXTS_OF} "Choisissez le dossier de ${GAME} (celui qui contient le dossier Gameface). Si le jeu est dans Steam, l'installation l'a déjà trouvé."
LangString dirDest ${TEXTS_OF} "Dossier du jeu"
LangString noGameHere ${TEXTS_OF} "Le jeu n'est pas dans ce dossier : il n'y a pas de Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nChoisissez le dossier de ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Cette version du jeu n'a pas été essayée avec samp-de ${VERSION} : le client peut ne pas fonctionner avec elle (par exemple après une mise à jour du jeu).$\r$\n$\r$\nInstaller quand même ?"
LangString gameRunning ${TEXTS_OF} "Le jeu est lancé. Fermez ${GAME} et cliquez sur « Réessayer »."
LangString cannotWrite ${TEXTS_OF} "Impossible d'écrire dans le dossier du jeu :$\r$\n$GameWin64$\r$\n$\r$\nLancez l'installation en tant qu'administrateur."
LangString keptOther ${TEXTS_OF} "Le dossier du jeu contenait une autre version.dll (celle d'un autre mod). Elle est conservée sous le nom ${KEPT_DLL} et reviendra si samp-de est supprimé."
LangString cannotKeep ${TEXTS_OF} "La version.dll d'un autre mod n'a pas pu être conservée. Rien n'a été modifié."
LangString damagedSetup ${TEXTS_OF} "Ce programme d'installation est endommagé : le client qu'il contient ne correspond pas. Téléchargez-le de nouveau."
LangString inUse ${TEXTS_OF} "La version.dll du dossier du jeu est utilisée. Fermez le jeu et tout ce qui la retient, puis relancez l'installation."
LangString verifyFailed ${TEXTS_OF} "Le client n'a pas pu être écrit dans le dossier du jeu : après la copie, le fichier est absent ou différent. Le plus souvent, un antivirus l'a pris : excluez le dossier du jeu et relancez l'installation."
LangString launcherFailed ${TEXTS_OF} "L'open.mp launcher n'a pas été installé (code $0). Le client est installé ; le launcher peut être installé plus tard."
LangString detailGame ${TEXTS_OF} "Dossier du jeu :"
LangString detailBuild ${TEXTS_OF} "Version du jeu :"
LangString buildKnown ${TEXTS_OF} "connue (Steam)"
LangString buildOther ${TEXTS_OF} "non essayée"
LangString detailKeep ${TEXTS_OF} "La version.dll d'un autre mod est conservée sous le nom ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Mise à jour du client samp-de"
LangString detailVerified ${TEXTS_OF} "Le client est écrit et vérifié (SHA-256 correct)."
LangString detailLauncher ${TEXTS_OF} "Installation de l'open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "L'open.mp launcher est installé :"
LangString runLauncher ${TEXTS_OF} "Lancer l'open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} est installé.$\r$\n$\r$\nRejoignez les serveurs depuis l'open.mp launcher. Si le GTA classique y est choisi : Paramètres → Jeu par défaut → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nLe launcher installe lui-même les nouvelles versions du client."
LangString needWin10x64 ${TEXTS_OF} "Windows 10 ou 11 en 64 bits est nécessaire."
LangString alreadyRunning ${TEXTS_OF} "L'installation de samp-de est déjà en cours."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP pour ${GAME})"
LangString unRemoved ${TEXTS_OF} "Le client samp-de a été retiré du dossier du jeu. Ses paramètres et journaux (samp-de.ini, samp-de*.log) restent."
LangString unRestored ${TEXTS_OF} "La version.dll d'un autre mod est de nouveau en place."

!undef TEXTS_OF
