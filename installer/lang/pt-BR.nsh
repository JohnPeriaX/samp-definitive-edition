; The texts of the setup: Português (Brasil)
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "PortugueseBR"
!define TEXTS_OF ${LANG_PORTUGUESEBR}

LangString welcomeTitle ${TEXTS_OF} "Instalação do samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Este programa coloca o samp-de, o cliente SA-MP para ${GAME}, na pasta do jogo e instala o open.mp launcher, com o qual você entra nos servidores.$\r$\n$\r$\nAberto sozinho (pela Steam), o jogo continua sendo o jogo normal.$\r$\n$\r$\nFeche o jogo antes de continuar e clique em $\"Próximo$\"."
LangString secClient ${TEXTS_OF} "Cliente samp-de"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "O cliente na pasta do jogo: version.dll ao lado de SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "O open.mp launcher com a Definitive Edition: lista de servidores, conexão, atualizações do cliente."
LangString dirTop ${TEXTS_OF} "Escolha a pasta do ${GAME} (a que contém a pasta Gameface). Se o jogo está na Steam, a instalação já a encontrou."
LangString dirDest ${TEXTS_OF} "Pasta do jogo"
LangString noGameHere ${TEXTS_OF} "O jogo não está nesta pasta: não há Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nEscolha a pasta do ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Esta versão do jogo não foi testada com o samp-de ${VERSION}: o cliente pode não funcionar com ela (por exemplo, depois de uma atualização do jogo).$\r$\n$\r$\nInstalar mesmo assim?"
LangString gameRunning ${TEXTS_OF} "O jogo está aberto. Feche o ${GAME} e clique em $\"Repetir$\"."
LangString cannotWrite ${TEXTS_OF} "Não é possível gravar na pasta do jogo:$\r$\n$GameWin64$\r$\n$\r$\nExecute a instalação como administrador."
LangString keptOther ${TEXTS_OF} "Na pasta do jogo havia outra version.dll (de outro mod). Ela fica guardada como ${KEPT_DLL} e volta se o samp-de for removido."
LangString cannotKeep ${TEXTS_OF} "Não foi possível guardar a version.dll de outro mod. Nada foi alterado."
LangString damagedSetup ${TEXTS_OF} "Este instalador está danificado: o cliente dentro dele não confere. Baixe-o de novo."
LangString inUse ${TEXTS_OF} "A version.dll da pasta do jogo está em uso. Feche o jogo e tudo o que a mantém aberta e execute a instalação de novo."
LangString verifyFailed ${TEXTS_OF} "Não foi possível gravar o cliente na pasta do jogo: depois da cópia, o arquivo sumiu ou está diferente. Quase sempre foi um antivírus: exclua a pasta do jogo dele e execute a instalação de novo."
LangString launcherFailed ${TEXTS_OF} "O open.mp launcher não foi instalado (código $0). O cliente está instalado; o launcher pode ser instalado depois."
LangString detailGame ${TEXTS_OF} "Pasta do jogo:"
LangString detailBuild ${TEXTS_OF} "Versão do jogo:"
LangString buildKnown ${TEXTS_OF} "conhecida (Steam)"
LangString buildOther ${TEXTS_OF} "não testada"
LangString detailKeep ${TEXTS_OF} "A version.dll de outro mod fica guardada como ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Atualizando o cliente samp-de"
LangString detailVerified ${TEXTS_OF} "O cliente foi gravado e conferido (SHA-256 correto)."
LangString detailLauncher ${TEXTS_OF} "Instalando o open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "O open.mp launcher está instalado:"
LangString runLauncher ${TEXTS_OF} "Abrir o open.mp launcher"
LangString finishText ${TEXTS_OF} "O samp-de ${VERSION} está instalado.$\r$\n$\r$\nEntre nos servidores pelo open.mp launcher. Se o GTA clássico estiver escolhido nele: Configurações → Jogo padrão → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nO launcher instala sozinho as novas versões do cliente."
LangString needWin10x64 ${TEXTS_OF} "É necessário Windows 10 ou 11 de 64 bits."
LangString alreadyRunning ${TEXTS_OF} "A instalação do samp-de já está aberta."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP para ${GAME})"
LangString unRemoved ${TEXTS_OF} "O cliente samp-de saiu da pasta do jogo. As configurações e os logs dele (samp-de.ini, samp-de*.log) continuam lá."
LangString unRestored ${TEXTS_OF} "A version.dll de outro mod está de volta no lugar."

!undef TEXTS_OF
