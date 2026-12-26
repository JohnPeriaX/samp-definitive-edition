; The texts of the setup: Español
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Spanish"
!define TEXTS_OF ${LANG_SPANISH}

LangString welcomeTitle ${TEXTS_OF} "Instalación de samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Este programa coloca samp-de, el cliente de SA-MP para ${GAME}, en la carpeta del juego e instala el open.mp launcher, con el que se entra en los servidores.$\r$\n$\r$\nSi se abre por sí solo (desde Steam), el juego sigue siendo el juego normal.$\r$\n$\r$\nCierra el juego antes de continuar y haz clic en $\"Siguiente$\"."
LangString secClient ${TEXTS_OF} "Cliente samp-de"
LangString secLauncher ${TEXTS_OF} "open.mp launcher"
LangString descClient ${TEXTS_OF} "El cliente en la carpeta del juego: version.dll junto a SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "El open.mp launcher con la Definitive Edition: lista de servidores, conexión, actualizaciones del cliente."
LangString dirTop ${TEXTS_OF} "Elige la carpeta de ${GAME} (la que contiene la carpeta Gameface). Si el juego está en Steam, la instalación ya la ha encontrado."
LangString dirDest ${TEXTS_OF} "Carpeta del juego"
LangString noGameHere ${TEXTS_OF} "El juego no está en esta carpeta: no hay Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nElige la carpeta de ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Esta versión del juego no se ha probado con samp-de ${VERSION}: puede que el cliente no funcione con ella (por ejemplo, tras una actualización del juego).$\r$\n$\r$\n¿Instalar de todos modos?"
LangString gameRunning ${TEXTS_OF} "El juego está abierto. Cierra ${GAME} y haz clic en $\"Reintentar$\"."
LangString cannotWrite ${TEXTS_OF} "No se puede escribir en la carpeta del juego:$\r$\n$GameWin64$\r$\n$\r$\nEjecuta la instalación como administrador."
LangString keptOther ${TEXTS_OF} "En la carpeta del juego había otra version.dll (de otro mod). Se conserva como ${KEPT_DLL} y volverá si se quita samp-de."
LangString cannotKeep ${TEXTS_OF} "No se ha podido conservar la version.dll de otro mod. No se ha cambiado nada."
LangString damagedSetup ${TEXTS_OF} "Este instalador está dañado: el cliente que contiene no coincide. Descárgalo otra vez."
LangString inUse ${TEXTS_OF} "La version.dll de la carpeta del juego está en uso. Cierra el juego y todo lo que la tenga abierta y vuelve a ejecutar la instalación."
LangString verifyFailed ${TEXTS_OF} "No se ha podido escribir el cliente en la carpeta del juego: después de copiarlo, el archivo falta o es distinto. Casi siempre es cosa de un antivirus: excluye la carpeta del juego y vuelve a ejecutar la instalación."
LangString launcherFailed ${TEXTS_OF} "El open.mp launcher no se ha instalado (código $0). El cliente está instalado; el launcher se puede instalar más tarde."
LangString detailGame ${TEXTS_OF} "Carpeta del juego:"
LangString detailBuild ${TEXTS_OF} "Versión del juego:"
LangString buildKnown ${TEXTS_OF} "conocida (Steam)"
LangString buildOther ${TEXTS_OF} "sin probar"
LangString detailKeep ${TEXTS_OF} "La version.dll de otro mod se conserva como ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Actualizando el cliente samp-de"
LangString detailVerified ${TEXTS_OF} "El cliente está escrito y comprobado (SHA-256 correcto)."
LangString detailLauncher ${TEXTS_OF} "Instalando el open.mp launcher..."
LangString detailLauncherDone ${TEXTS_OF} "El open.mp launcher está instalado:"
LangString runLauncher ${TEXTS_OF} "Abrir el open.mp launcher"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} está instalado.$\r$\n$\r$\nEntra en los servidores desde el open.mp launcher. Si allí está elegido el GTA clásico: Configuración → Juego predeterminado → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nEl launcher instala por sí solo las versiones nuevas del cliente."
LangString needWin10x64 ${TEXTS_OF} "Se necesita Windows 10 u 11 de 64 bits."
LangString alreadyRunning ${TEXTS_OF} "La instalación de samp-de ya está en marcha."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP para ${GAME})"
LangString unRemoved ${TEXTS_OF} "El cliente samp-de se ha quitado de la carpeta del juego. Sus ajustes y registros (samp-de.ini, samp-de*.log) se conservan."
LangString unRestored ${TEXTS_OF} "La version.dll de otro mod vuelve a estar en su sitio."

!undef TEXTS_OF
