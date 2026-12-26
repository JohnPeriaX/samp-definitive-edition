; The texts of the setup: Русский
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Russian"
!define TEXTS_OF ${LANG_RUSSIAN}

LangString welcomeTitle ${TEXTS_OF} "Установка samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Мастер установит samp-de — клиент SA-MP для ${GAME} — в папку игры и лаунчер open.mp, через который вы заходите на серверы.$\r$\n$\r$\nЗапущенная сама по себе (через Steam) игра останется обычной игрой.$\r$\n$\r$\nЗакройте игру перед установкой и нажмите «Далее»."
LangString secClient ${TEXTS_OF} "Клиент samp-de"
LangString secLauncher ${TEXTS_OF} "Лаунчер open.mp"
LangString descClient ${TEXTS_OF} "Клиент в папке игры: version.dll рядом с SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "Лаунчер open.mp с Definitive Edition: список серверов, вход на сервер, обновления клиента."
LangString dirTop ${TEXTS_OF} "Выберите папку ${GAME} (в ней есть папка Gameface). Если игра стоит в Steam, установщик уже нашёл её."
LangString dirDest ${TEXTS_OF} "Папка игры"
LangString noGameHere ${TEXTS_OF} "В этой папке нет игры: не найден Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nВыберите папку ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Эта версия игры не проверена с samp-de ${VERSION}: клиент может не заработать (например, после обновления игры).$\r$\n$\r$\nВсё равно установить?"
LangString gameRunning ${TEXTS_OF} "Игра запущена. Закройте ${GAME} и нажмите «Повтор»."
LangString cannotWrite ${TEXTS_OF} "Нет доступа к папке игры:$\r$\n$GameWin64$\r$\n$\r$\nЗапустите установку от имени администратора."
LangString keptOther ${TEXTS_OF} "В папке игры был другой version.dll (файл другого мода). Он сохранён как ${KEPT_DLL} и вернётся на место, если удалить samp-de."
LangString cannotKeep ${TEXTS_OF} "Не удалось сохранить version.dll другого мода. Ничего не изменено."
LangString damagedSetup ${TEXTS_OF} "Установщик повреждён: клиент внутри него не совпадает. Скачайте установщик заново."
LangString inUse ${TEXTS_OF} "version.dll в папке игры занят. Закройте игру и программы, которые её держат, и запустите установку снова."
LangString verifyFailed ${TEXTS_OF} "Клиент не удалось записать в папку игры: после копирования файл пропал или изменился. Чаще всего его убирает антивирус — добавьте папку игры в исключения и запустите установку снова."
LangString launcherFailed ${TEXTS_OF} "Лаунчер open.mp не установился (код $0). Клиент установлен, лаунчер можно поставить позже."
LangString detailGame ${TEXTS_OF} "Папка игры:"
LangString detailBuild ${TEXTS_OF} "Версия игры:"
LangString buildKnown ${TEXTS_OF} "проверенная (Steam)"
LangString buildOther ${TEXTS_OF} "не проверенная"
LangString detailKeep ${TEXTS_OF} "Сохраняю version.dll другого мода как ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Обновляю клиент samp-de"
LangString detailVerified ${TEXTS_OF} "Клиент записан и проверен (SHA-256 совпадает)."
LangString detailLauncher ${TEXTS_OF} "Устанавливаю лаунчер open.mp..."
LangString detailLauncherDone ${TEXTS_OF} "Лаунчер open.mp установлен:"
LangString runLauncher ${TEXTS_OF} "Запустить лаунчер open.mp"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} установлен.$\r$\n$\r$\nЗаходите на серверы через лаунчер open.mp. Если в нём выбрана классическая GTA: Настройки → Игра по умолчанию → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nНовые версии клиента лаунчер ставит сам."
LangString needWin10x64 ${TEXTS_OF} "Нужна 64-разрядная Windows 10 или 11."
LangString alreadyRunning ${TEXTS_OF} "Установка samp-de уже запущена."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP для ${GAME})"
LangString unRemoved ${TEXTS_OF} "Клиент samp-de убран из папки игры. Настройки и логи (samp-de.ini, samp-de*.log) остались."
LangString unRestored ${TEXTS_OF} "version.dll другого мода возвращён на место."

!undef TEXTS_OF
