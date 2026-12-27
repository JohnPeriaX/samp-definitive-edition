; The texts of the setup: Українська
;
; To translate: copy this file, name the copy after the language (de.nsh, pl.nsh ...), put the name NSIS has for the
; language into the two lines below, translate what stands in quotes, and include the file in samp-de.nsi.
; $\r$\n is a new line; what stands in ${...} is filled in when the setup is built, $0 and $GameWin64 while it runs.

!insertmacro MUI_LANGUAGE "Ukrainian"
!define TEXTS_OF ${LANG_UKRAINIAN}

LangString welcomeTitle ${TEXTS_OF} "Встановлення samp-de ${VERSION}"
LangString welcomeText ${TEXTS_OF} "Майстер встановить samp-de — клієнт SA-MP для ${GAME} — у теку гри та лаунчер open.mp, через який ви заходите на сервери.$\r$\n$\r$\nЗапущена сама собою (через Steam) гра залишиться звичайною грою.$\r$\n$\r$\nЗакрийте гру перед встановленням і натисніть «Далі»."
LangString secClient ${TEXTS_OF} "Клієнт samp-de"
LangString secLauncher ${TEXTS_OF} "Лаунчер open.mp"
LangString descClient ${TEXTS_OF} "Клієнт у теці гри: version.dll поруч із SanAndreas.exe."
LangString descLauncher ${TEXTS_OF} "Лаунчер open.mp з Definitive Edition: список серверів, вхід на сервер, оновлення клієнта."
LangString dirTop ${TEXTS_OF} "Виберіть теку ${GAME} (у ній є тека Gameface). Якщо гра стоїть у Steam, встановлювач уже знайшов її."
LangString dirDest ${TEXTS_OF} "Тека гри"
LangString noGameHere ${TEXTS_OF} "У цій теці немає гри: не знайдено Gameface\Binaries\Win64\SanAndreas.exe.$\r$\n$\r$\nВиберіть теку ${GAME}."
LangString unknownBuild ${TEXTS_OF} "Цю версію гри не перевіряли з samp-de ${VERSION}: клієнт може не запрацювати (наприклад, після оновлення гри).$\r$\n$\r$\nУсе одно встановити?"
LangString gameRunning ${TEXTS_OF} "Гру запущено. Закрийте ${GAME} і натисніть «Повторити»."
LangString cannotWrite ${TEXTS_OF} "Немає доступу до теки гри:$\r$\n$GameWin64$\r$\n$\r$\nЗапустіть встановлення від імені адміністратора."
LangString keptOther ${TEXTS_OF} "У теці гри був інший version.dll (файл іншого мода). Його збережено як ${KEPT_DLL}, і він повернеться на місце, якщо видалити samp-de."
LangString cannotKeep ${TEXTS_OF} "Не вдалося зберегти version.dll іншого мода. Нічого не змінено."
LangString damagedSetup ${TEXTS_OF} "Встановлювач пошкоджено: клієнт у ньому не збігається. Завантажте встановлювач знову."
LangString inUse ${TEXTS_OF} "version.dll у теці гри зайнятий. Закрийте гру і програми, які його тримають, та запустіть встановлення знову."
LangString verifyFailed ${TEXTS_OF} "Клієнт не вдалося записати в теку гри: після копіювання файл зник або змінився. Найчастіше його прибирає антивірус — додайте теку гри у винятки і запустіть встановлення знову."
LangString launcherFailed ${TEXTS_OF} "Лаунчер open.mp не встановився (код $0). Клієнт встановлено, лаунчер можна поставити пізніше."
LangString detailGame ${TEXTS_OF} "Тека гри:"
LangString detailBuild ${TEXTS_OF} "Версія гри:"
LangString buildKnown ${TEXTS_OF} "перевірена (Steam)"
LangString buildOther ${TEXTS_OF} "не перевірена"
LangString detailKeep ${TEXTS_OF} "Зберігаю version.dll іншого мода як ${KEPT_DLL}"
LangString detailUpdate ${TEXTS_OF} "Оновлюю клієнт samp-de"
LangString detailVerified ${TEXTS_OF} "Клієнт записано і перевірено (SHA-256 збігається)."
LangString detailLauncher ${TEXTS_OF} "Встановлюю лаунчер open.mp..."
LangString detailLauncherDone ${TEXTS_OF} "Лаунчер open.mp встановлено:"
LangString runLauncher ${TEXTS_OF} "Запустити лаунчер open.mp"
LangString finishText ${TEXTS_OF} "samp-de ${VERSION} встановлено.$\r$\n$\r$\nЗаходьте на сервери через лаунчер open.mp. Якщо в ньому вибрано класичну GTA: Налаштування → Гра за замовчуванням → GTA: San Andreas - The Definitive Edition.$\r$\n$\r$\nНові версії клієнта лаунчер ставить сам."
LangString needWin10x64 ${TEXTS_OF} "Потрібна 64-розрядна Windows 10 або 11."
LangString alreadyRunning ${TEXTS_OF} "Встановлення samp-de вже запущено."
LangString displayName ${TEXTS_OF} "samp-de (SA-MP для ${GAME})"
LangString unRemoved ${TEXTS_OF} "Клієнт samp-de прибрано з теки гри. Налаштування і логи (samp-de.ini, samp-de*.log) залишилися."
LangString unRestored ${TEXTS_OF} "version.dll іншого мода повернуто на місце."

!undef TEXTS_OF
