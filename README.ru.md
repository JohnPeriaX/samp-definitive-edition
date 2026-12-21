<p align="center">
  <img src="docs/logo.svg" alt="SA-MP: Definitive Edition" width="560">
</p>

<p align="center">
  <b>Мультиплеер SA-MP для GTA San Andreas: The Definitive Edition</b><br>
  Заходите на обычные серверы SA-MP 0.3.7 и open.mp прямо из Definitive Edition.
</p>

<p align="center">
  <a href="https://github.com/PainFrenemy2/samp-definitive-edition/releases/latest"><img src="https://img.shields.io/github/v/release/PainFrenemy2/samp-definitive-edition?label=%D1%81%D0%BA%D0%B0%D1%87%D0%B0%D1%82%D1%8C&color=f0a830" alt="Скачать"></a>
  <img src="https://img.shields.io/badge/SA--MP-0.3.7--R2-a9c4e4" alt="SA-MP 0.3.7-R2">
  <img src="https://img.shields.io/badge/open.mp-%D1%81%D0%BE%D0%B2%D0%BC%D0%B5%D1%81%D1%82%D0%B8%D0%BC-2f5a26" alt="Совместим с open.mp">
  <img src="https://img.shields.io/badge/%D0%B8%D0%B3%D1%80%D0%B0-%D1%82%D0%BE%D0%BB%D1%8C%D0%BA%D0%BE%20Steam-1b2838" alt="Только Steam">
  <a href="https://www.youtube.com/@null-code"><img src="https://img.shields.io/badge/YouTube-null%20code-ff0000?logo=youtube&logoColor=white" alt="YouTube: null code"></a>
</p>

<p align="center">
  <a href="#требования">Требования</a> ·
  <a href="#установка">Установка</a> ·
  <a href="#вопросы">Вопросы</a> ·
  <a href="#лицензия">Лицензия</a> ·
  <a href="README.md">English</a>
</p>

---

**SA-MP: Definitive Edition** (SA-MP DE) — клиент SA-MP для GTA San Andreas: The Definitive Edition. Он работает по
протоколу SA-MP 0.3.7, поэтому играет на уже существующих серверах, и ведёт себя как оригинальный клиент SA-MP: тот же
чат, диалоги, текстдравы, синхронизация и правила, но с графикой Definitive Edition.

Клиент — это один файл `version.dll` рядом с игрой; сама игра не меняется. На серверы заходят через
[лаунчер open.mp](launcher/), как раньше через браузер серверов SA-MP. Если запустить игру саму по себе (из Steam),
это обычная игра с сюжетом.

<p align="center">
  <a href="https://www.youtube.com/watch?v=RdYp5cEgyu8"><img src="docs/screens/sunset.jpg" alt="SA-MP DE на сервере на закате: смотреть видео" width="100%"></a>
  <br><a href="https://www.youtube.com/watch?v=RdYp5cEgyu8"><b>▶ Смотреть видео на YouTube</b></a> · канал <a href="https://www.youtube.com/@null-code">null code</a>
</p>

<p align="center">
  <img src="docs/screens/players.jpg" alt="Игроки с никами над головой в полицейском участке" width="49%">
  <img src="docs/screens/stats.jpg" alt="Диалог сервера" width="49%">
  <img src="docs/screens/street.jpg" alt="Пешком по Лос-Сантосу" width="49%">
  <img src="docs/screens/pershing.jpg" alt="Першинг-сквер" width="49%">
</p>

> [!NOTE]
> Проект в разработке, новые сборки выходят часто. Что уже сделано, а что ещё нет — в списке
> [Features](README.md#features) (на английском).

## Требования

- **GTA San Andreas: The Definitive Edition, купленная в [Steam](https://store.steampowered.com/app/1547000/)** и
  обновлённая до последней версии. Клиент сделан только под версию из Steam и проверяет игру, в которой запущен.
  **Пиратские копии не поддерживаются и не работают**, помощи по ним нет. Версии из других магазинов не проверялись.
- Windows 10 или 11, 64-битная.
- Интернет (серверы и обновления лаунчера).

## Установка

1. **Игра.** Установите Definitive Edition из Steam. Один раз запустите её из Steam, войдите в Rockstar Games Launcher,
   который она откроет, и выйдите из игры.
2. **Скачайте** `samp-de-<версия>-setup.exe` из
   [последнего релиза](https://github.com/PainFrenemy2/samp-definitive-edition/releases/latest).
3. **Запустите установщик.** Если Windows покажет «Система Windows защитила ваш компьютер», нажмите
   *Подробнее → Выполнить в любом случае*: у установщика пока нет цифровой подписи. Установщик сам найдёт игру,
   проверит, что это версия из Steam, положит клиент рядом с `SanAndreas.exe` и установит лаунчер open.mp с
   поддержкой Definitive Edition.
4. **Откройте лаунчер open.mp**, выберите сервер и нажмите на него. В окне входа выберите
   **SA-MP Version → Definitive Edition**, впишите ник и войдите. Чтобы так играть на всех серверах, выберите
   *Настройки → Игра по умолчанию → GTA: San Andreas - The Definitive Edition*.
5. **Игра запустится через Steam и подключится к серверу.**

Чтобы пройти сюжет, запускайте игру из Steam как обычно: без лаунчера это обычная игра.

**Обновления приходят сами.** Когда выходит новый клиент, лаунчер ставит его сам (при своём запуске и ещё раз перед
входом на сервер), и так же обновляет себя.

**Удаление:** *Параметры → Приложения → samp-de* удаляет клиент (если установщик нашёл на его месте `version.dll`
другого мода, тот вернётся на место); лаунчер open.mp удаляется там же отдельно.

<details>
<summary>Вручную, без установщика</summary>

1. Положите `version.dll` из релиза в `GTA San Andreas - The Definitive Edition\Gameface\Binaries\Win64\`, рядом с
   `SanAndreas.exe`.
2. Заходите на сервер через лаунчер (работает и так:
   `omp-launcher.exe -h 127.0.0.1 -p 7777 -n Ваш_Ник -g "<папка игры>"`) или впишите сервер в `samp-de.ini` (он
   появится после первого запуска) и включите вход при каждом запуске:

   ```ini
   [server]
   host=127.0.0.1
   port=7777
   name=Ваш_Ник
   password=

   [boot]
   online=always
   ```

Чтобы удалить, удалите `version.dll`.

</details>

## Вопросы

**На какие серверы можно зайти?** На любые серверы SA-MP 0.3.7 и open.mp. Клиент представляется как 0.3.7-R2.

**Почему только Steam?** Клиент работает с кодом самой игры, а он отличается от сборки к сборке. Клиент сделан и
проверен под текущую версию из Steam. Пиратская копия — это другая, изменённая сборка: она не поддерживается.

**Вместо сервера запускается сюжет.** Заходите через лаунчер open.mp с выбранной *Definitive Edition*: из Steam игра
запускается обычной. Если всё равно так, создайте issue и приложите `samp-de.log` из папки игры
`Gameface\Binaries\Win64`.

**Windows пишет «Система Windows защитила ваш компьютер».** У установщика пока нет цифровой подписи:
*Подробнее → Выполнить в любом случае*.

**Антивирус удаляет `version.dll`.** Клиент подключается к игре так же, как многие моды, — файлом `version.dll` рядом
с игрой, и некоторым антивирусам это не нравится. Весь исходный код здесь; добавьте папку игры в исключения или
соберите клиент сами.

**Нужна ли оригинальная GTA San Andreas (2004)?** Нет. Если она установлена, укажите её папку как `original_game` в
`samp-de.ini`, и клиент возьмёт из неё картинки для текстдравов, которых нет в Definitive Edition.

**Вышло обновление игры.** Оно может сдвинуть адреса, которыми пользуется клиент; тогда выйдет новая сборка, и
лаунчер поставит её сам.

**Сервер кикает.** Создайте issue: что вы делали, текст кика и `samp-de.debug.log` из папки игры (сначала уберите
из него пароли и всё личное).

**Как вернуться к обычной игре?** Запустите её из Steam: без лаунчера это обычная игра. Удалить клиент:
*Параметры → Приложения → samp-de* или просто удалить `version.dll`.

## Лицензия

**Клиент, установщик и всё остальное в проекте** распространяются по
[лицензии SA-MP: Definitive Edition](LICENSE): исходный код открыт, но только для некоммерческого использования.
Коротко (юридическую силу имеет сама лицензия, на английском):

- Пользоваться, изучать, менять и делиться можно бесплатно и **только некоммерчески**: нельзя продавать, давать
  доступ за деньги, выкладывать за плату или через рекламные ссылки, встраивать в платные продукты.
- Каждая копия и каждая изменённая версия сохраняет лицензию, упоминание авторов и **логотип null/code** на экране
  загрузки — без изменений и так же заметно.
- Изменённая версия должна говорить, что она изменена, указывать *SA-MP: Definitive Edition by PainFrenemy
  (null/code)* со ссылкой сюда и выкладываться под этой же лицензией вместе с полным исходным кодом.
- На всё остальное, включая коммерческое использование, нужно письменное разрешение: создайте issue.

**Лаунчер** в папке `launcher/` — это изменённый лаунчер open.mp. Он остаётся под своей лицензией,
[MPL 2.0 с дополнением open.mp о товарных знаках](launcher/LICENSE), и, как она требует, сохраняет название, иконки
и оформление open.mp без изменений; его исходный код — папка `launcher/`.

Чужой код и логотипы остаются под своими лицензиями: см. [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Авторы

- Сделал **PainFrenemy · null/code** ([YouTube](https://www.youtube.com/@null-code)).
- Команда [open.mp](https://open.mp) — за лаунчер.
- Команда SA-MP — за клиент и протокол, на которые равняется этот.
- [FreeType](https://freetype.org), [Dear ImGui](https://github.com/ocornut/imgui),
  [MinHook](https://github.com/TsudaKageyu/minhook) и [stb](https://github.com/nothings/stb).

## Отказ от ответственности

Фанатский проект. Не связан с Rockstar Games, Take-Two Interactive, командой SA-MP и open.mp и не одобрен ими.
Нужна своя копия игры из Steam; в репозитории и релизах нет файлов игры.
