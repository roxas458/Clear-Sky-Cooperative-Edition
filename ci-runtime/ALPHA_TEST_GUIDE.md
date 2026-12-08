# Clear Sky Together 0.64.8 — руководство для закрытого альфа-тестирования

**Экспериментальная версия, не стабильный релиз.** Требуется законно установленная S.T.A.L.K.E.R. Clear Sky с совместимыми игровыми ресурсами. Сборка не заменяет оригинальную игру. Сохраняйте оригинальные patches и fsgame.ltx; пакет не содержит их. Для Clear Sky требуется отдельный совместимый gamedata. См. SHARED_WORLD_GUIDE.md. До установки скопируйте всю чистую папку игры или создайте отдельную тестовую установку. Сохраните отдельно оригинальные сейвы, fsgame.ltx, bin, закрытые cst_profiles, cst_persistent и cst_campaigns. Именованные кампании описаны в ARCHITECTURE_032.md; Windows-сборка только по явному запросу: workflow_dispatch или изменение ci/BUILD_REQUEST.txt. Не переносите активные профили между компьютерами и не меняйте файлы во время работы игры/сервера.

## Native Cooperative Overhaul — рабочая версия 0.64.9

Обычный вход через `bin/xrEngine.exe` → Cooperative. Список доверенных серверов теперь первый пункт; прямой IP и именованные кампании сохранены. В Join by IP синхронизация NPC и режим entities находятся в Advanced settings. Единственная поддерживаемая точка входа для игрока — `bin/xrEngine.exe`. Внешний `CST_LAUNCHER.exe` больше не поставляется; внутренние worker/helper в bin необходимы нативному меню.

Служебные процессы нативного лобби создаются без консоли. Логи: `cst_profiles/service_logs/` (отдельно сервер и worker). Служебные процессы не получают дескрипторы IPC лобби. Скрытый сервер может оставаться запущенным после выхода. Для серверов, созданных новым нативным меню из этой установки, выберите Cooperative → Stop local server → Confirm stop (idle only). Сервер принимает остановку только без активных сокетов, игроков, участников предварительного лобби и неиспользованных билетов перехода. Остановка через локальные события Windows; сетевой команды или принудительного завершения нет. Старые серверы лаунчера и серверы других установок не управляются этим пунктом. При Server busy завершите сохранение, выйдите из игровой сессии и лобби на всех клиентах, затем повторите. Campaign Transition: сначала сохраните игру вручную и выйдите из загруженной локации штатной командой игры. В главном меню изолированного клиента откройте Cooperative → Leave cooperative session → Confirm return to main menu. Служебный worker дождётся нормального завершения текущего движка, освободит блокировку изолированного профиля и запустит --single с оригинальным fsgame.ltx и очищенным окружением CST. Обычный выход и аварийное завершение не инициируют повторный запуск. Перед восстановлением обычного профиля закройте другие экземпляры, запущенные напрямую через xrEngine.exe: их профиль не защищён блокировкой worker. Одновременный возврат двух клиентов не поддерживается (обычный профиль имеет одну блокировку). Сервер не останавливается автоматически; используйте Stop local server после выхода всех игроков. Автосохранение, загрузка общей кампании и переход без перезапуска движка ещё не реализованы. Проверка нового поведения включена в Windows CI, но ещё не выполнена. Перезапуск OpenXRay для раздельных профилей, ручная загрузка общего контрольного сохранения и оригинальное вступление пока не изменены. Windows-компиляция и тестирование нового интерфейса обязательны; номер установочного пакета остаётся 0.64.8 до завершения интеграции.

Native UI Redesign: новая внутриигровая двухколоночная панель использует исходные шрифты OpenXRay, цветные карточки, заголовок текущего раздела и сведения о выбранном сервере или лобби. Левая колонка — действия, правая — кампания, карта, игроки, задержка и статусы. Прямой клик мышью, клавиатура и возврат в обычное меню сохранены. Новая оригинальная текстура `gamedata/textures/cst/menu_fill.dds` входит в проверяемый архив; она не заменяет оригинальные ресурсы. Если текстура недоступна движку или родительская область слишком мала, остаётся прежнее меню. Текст пока английский. Локально проверена выделенная геометрия C++ (32 варианта размера и числа строк) и декодирование DDS. Полная компиляция Windows и внешний вид в настоящей игре ещё не проверены. Перед переходом к следующему архитектурному этапу проверьте все 12 страниц, мышь/клавиатуру, смену разрешения, возврат к одиночной игре, недоступную текстуру, длинные значения, статусы лобби и сохранение стандартного интерфейса.

Seamless Connection — промежуточный этап: при входе в кампанию скрытый worker заранее создаёт/проверяет целевой изолированный профиль, захватывает его блокировку и подготавливает окружение. Лобби разрешает завершение текущего движка только после сигнала готовности worker. Новый движок не запускается до подтверждённого завершения старого процесса и повторной проверки допуска сервером. Отмена, ошибка подготовки или истечение ожидания отменяют запуск. Ошибка Profile unavailable отображается без намеренного закрытия текущей игры. Сценарий резервации профиля, отмены и разрешённого старта добавлен в Windows CI с тестовым движком. Это ещё не подключение без перезапуска: OpenXRay монтирует каталоги сохранений при старте, а CST читает сетевую конфигурацию из окружения процесса. Динамическая смена профилей и активация сетевой сессии внутри уже запущенного движка требуют отдельной реализации и проверки. Windows CI пока не запускался.

Runtime Session Activation: для клиента, созданного через подготовленный переход нативного лобби, состояние активации хранится внутри xrGame и совместно используется игровым меню и сетевым hook. Перед началом работы bridge проверяются готовность мира, изолированная роль lan_host/lan_guest, IP, имя и формат одноразового допуска. Изменение идентичности после подготовки блокирует повторную инициализацию. Проверка допуска сервером и прежние правила подключения остаются обязательными; статус Bridge started не означает Online. В Cooperative изолированного клиента до первой инициализации bridge доступно Pause/Resume network activation. Перед загрузкой мира обязательно возобновите активацию; автоматического запрета одиночной загрузки в приостановленном профиле пока нет. Билет лобби может истечь, поэтому не оставляйте его в паузе надолго. После первого запроса запуска переключение заблокировано, активный bridge не отключается этим пунктом. Обычная одиночная игра и старые способы запуска сохраняют прежнюю схему. Локальная C++17 проверка модели прошла (точные хеши исходников и теста сверены с GitHub); тесты наследования маркеров и полная компиляция Windows ещё не выполнены. Динамическая смена файлового профиля, повторный вход через новое лобби без перезапуска и автоматическая загрузка кампании остаются следующими задачами.

Runtime Session Deactivation: для подготовленного изолированного клиента сохраните игру вручную, выйдите из загруженной локации штатным способом и откройте Cooperative → Disconnect network → Confirm disconnect. Существующий CLevel::~CLevel вызывает cst_engine::shutdown(), который очищает объекты, останавливает bridge (ожидает завершения потока) и освобождает DLL. Новый контроллер учитывает результат FreeLibrary и проверяет, что module, tick и stop очищены. При неподтверждённой очистке повторный сетевой запуск блокируется; потребуется перезапуск. При успешном отключении очищаются параметры IP, порта, имени и билета текущего процесса, но сохраняются файловый профиль и возможность обычного возврата через Leave cooperative session. В том же процессе повторная активация запрещена. Открывать другое лобби без перезапуска пока нельзя. Сервер не выключается автоматически, неиспользованный допуск может сохраняться до истечения срока. Отдельная остановка сервера остаётся в главном меню; автосохранение не добавлено. Тест модели C++17 выполнен локально с -Wall -Wextra -Werror -pedantic, хеши проверенных файлов сверены с GitHub. Тест реальной DLL дополнен проверками освобождения серверного слота, повторной остановки, статуса OFFLINE и отсутствия повторного подключения. Он включён в существующий Windows CI, но ещё не запускался. Полный игровой сценарий, переход профилей и компиляция OpenXRay требуют проверки.

Dynamic Profile Switching — подготовительный этап. Нативный staged worker до создания профиля проверяет структуру оригинального LTX после подстановки изолированного корня: $app_data_root$, $game_saves$, $logs$, $screenshots$ должны однозначно вести в ожидаемые каталоги. Существующие перенаправленные каталоги и файлы с reparse-point не принимаются; после подготовки проверяются фактические директории. Перед активацией bridge движок сверяет четыре подключённых FS-пути с ожидаемыми каталогами этой установки. Ошибка блокирует сетевую активацию; при входе в меню сессии отображается Profile mismatch. Нестандартные схемы fsgame.ltx могут быть отклонены; не заменяйте оригинальный файл ради обхода проверки. Legacy способы запуска не изменены. Это не исчерпывающая защита всех путей и файлов игры и не разрешение на динамический remount. Новый переносимый модуль csce_profile_switch.hpp содержит модель транзакции четырёх алиасов с проверкой обеих блокировок, отсутствия активных потребителей, целевого состояния и отката при ошибке. Пока адаптер настоящего FS не подключён: отдельные кэши CLocatorAPI, g_last_saved_game, настройки, открытые журналы, сохранения скриптов и другие потребители требуют дополнительного аудита. Никакого изменения подключённых FS-путей в работающем движке не выполняется; существующий staged restart остаётся рабочей схемой перехода. Локальный C++17 тест модели и LTX-парсера прошёл с -Wall -Wextra -Werror -pedantic, хеши файлов b806ccd71cb064e21d0f8f60cda5a10b613a079e и 6d40e8c6f53695e04126f5fc6f630082c02647d5 совпадают с GitHub. Windows CI дополнен тестом отказа до создания профиля при перенаправленном save-алиасе; не запускался. Компиляция OpenXRay и проверка монтирования в игре ещё не выполнены.

Runtime Filesystem Integration: первый адаптер реального CLocatorAPI подключён в xrCore, но только как изолированная диагностическая лаборатория. После будущей сборки Windows x64 в главном меню (без загруженной локации и активного bridge) выполните в консоли `cst_fs_lab run`. Лаборатория создаёт уникальные временные каталоги a/b с тестовыми файлами, собственный экземпляр CLocatorAPI и четыре тестовых алиаса. Проверяются переадресация FS_Path::_set_root, обновление индекса CLocatorAPI::rescan_path, совпадение реального содержимого с file_list/exist, переход обратно и откат при частичном изменении каждого алиаса. Смена содержимого целевого каталога после индексации позволяет выявить устаревшие записи. Глобальный FS, оригинальный fsgame.ltx, файлы сохранений и рабочие профили не переназначаются. Удаляются только созданные тестовые имена, без рекурсивного удаления дерева. Из-за ограничения string256 в Register диагностический тест отказывает при слишком длинном или неподдерживаемом временном пути. Дополнительно транзакционная модель теперь выполняет откат и при исключениях; ошибка самого отката возвращает RollbackFailed. Локальный C++17 тест модели с -Wall -Wextra -Werror -pedantic прошёл; git blob SHA e290f329eb505a606057abc79eb761ad8b514361 и df59d3d5b1ac54f025b6bc3c9f9c051b1e289b09 сверены. Проверка на настоящем locator и сборка Windows ещё не выполнены, поэтому сообщение Runtime filesystem lab: PASS пока не подтверждено. До подключения рабочих алиасов необходимо подтвердить этот тест и отдельно проверить сохранения/последнее сохранение, пользовательские настройки, открытый лог, загрузки и владение блокировками при переходе. Не включать глобальный remount до завершения этих проверок.

Profile Consumer Integration: кэш имени последнего сохранения теперь привязан к фактически разрешённому $game_saves$. При смене или отсутствии каталога имя очищается перед проверкой кнопки Continue, командой load_last_save и сериализацией имени в настройки; одинаковые имена в разных профилях не считаются одной записью. Штатные пути сохранения, загрузки и установки имени из конфигурации фиксируют его принадлежность к текущему каталогу. Проверка валидности сохранения возвращает false, если файл не удалось открыть после проверки индекса. В xrEngine перед execUserScript запоминается исходный $app_data_root$; автоматический cfg_save без аргументов отклоняется при изменении корня. Это защита от переноса настроек между профилями, а не реализация перезагрузки user.ltx: явно указанные команды конфигурации сохраняют прежнее поведение. Открытый лог остаётся в исходном каталоге. Для диагностики команда `cst_fs_lab consumers` сравнивает путь открытого журнала с текущим $logs$ и сообщает current profile, no active writer или different or unresolved profile; она не перемещает и не закрывает журнал. Локальный C++17 тест модели профилей прошёл с -Wall -Wextra -Werror -pedantic; git blob SHA заголовка 33e3d9acd0bf9f89b57992fb01c34f57c18a7d66 и теста 81f6456e2d5d60df1d3a9bedac3997dacddd9ad5 совпали с GitHub. Тест зарегистрирован в CTest, проверки интеграции добавлены в source preflight. Компиляция и тесты настоящего движка ещё не выполнялись. Динамическая перезагрузка настроек, обновление уже открытых диалогов сохранений, сброс прочих игровых/скриптовых кэшей, ротация журнала, владение блокировками и переключение глобальных алиасов пока не реализованы. Не включать рабочий remount до полной сборки и проверки потребителей.

Automatic Campaign Loading — первая реализация загрузки проверенной локальной копии. Сборка №49 предыдущего состояния завершилась успешно. Нативное лобби после выдачи допуска запрашивает PREPLAN: сервер возвращает идентификатор кампании, ревизию опубликованного checkpoint, размер и FNV-1a контрольную сумму (проверка целостности, не криптографическая аутентификация). Запрос требует действительного допуска того же участника. При изменении кампании/ревизии относительно первоначального SERVERINFO переход отменяется. Скрытый worker передаёт план только подготовленному изолированному клиенту; старые способы запуска и одиночный режим не получают план. При первом подходящем кадре главного меню Clear Sky клиент с проверенными файловыми алиасами и состоянием Armed ищет только ранее импортированные cst_team_<цифры>.sav. Поиск ограничен 4096 записями каталога и 32 кандидатами, каждый файл ограничен 16 MiB. Сверяются размер, контрольная сумма, заголовок сохранения и содержимое, доступное через файловую систему движка. При совпадении вызывается штатный start server(<имя>/single/alife/load) один раз. Не выполняется автоматическая загрузка произвольного старого сохранения, создание новой кампании, запись/удаление файлов или скачивание недостающей контрольной точки. При отсутствии подходящей копии или опубликованной точки сохраняется прежний ручной сценарий; статус виден в меню сессии и журнале. Локальный C++17 тест модели прошёл с -Wall -Wextra -Werror -pedantic; git blob SHA заголовка bcdeb99a4dda648398e647cf67597c972472a178 и теста a9f205c85b3836f13b321dd99d0a0f6282d06577 сверены. Тесты PREPLAN для пустой и сохранённой кампании, чужого допуска и передачи плана worker добавлены к существующему Windows CI; новая компиляция и настоящая загрузка игры пока не проверены. Участники по-прежнему используют раздельные профили; серверный план не является гарантией синхронного вступления, полного восстановления мира или поддержки перехода без перезапуска. Следующий шаг — доставка подтверждённого checkpoint до загрузки мира, затем совместное начало новой игры.

Automatic Checkpoint Transfer: подготовленный участник нативного лобби получает опубликованный checkpoint через PREGET до закрытия старого игрового окна. Каждая порция (до 64 КиБ исходных данных, hex в протоколе) требует действительного допуска того же committed участника, актуальной ревизии и допустимого смещения. Прежний CHECKPOINT GET не изменён. Лимит сохранения — 16 МиБ, ограничение времени передачи — 40 секунд (плюс существующие сроки лобби), запросы идут с интервалом не менее 110 мс. Лобби отображает Checkpoint: N%. При обрыве, неверном размере/заголовке/FNV-1a или изменении ревизии переход отменяется; временная копия удаляется при штатном завершении helper. Worker под блокировкой целевого изолированного профиля заново проверяет временный файл, публикует его через MoveFileW без замены существующего сохранения, передаёт движку точное имя CST_BOOT_FILE, не передаёт путь временного файла. Перед закрытием меню и перед окончательным запуском helper повторно проверяет PREPLAN. При поздней отмене после публикации проверенный импорт может остаться в профиле. Движок проверяет выбранный файл повторно перед штатной загрузкой. При пустой кампании ничего не скачивается, новая игра пока запускается вручную. Перезапуск движка остаётся. Используйте одинаковые сборки на доверенной частной сети; FNV-1a не является криптографической защитой, данные не шифруются. Локальный C++17 тест дескриптора и сборки порций прошёл с -Wall -Wextra -Werror -pedantic; Git blob SHA 2f8022c52e1d2228a5e2657ef7a8868ae6ed2efa и 89a50cad4dc849242957abe88af0a88bcfc985ce сверены. Серверные регрессии PREGET и тест worker (действительный импорт, повреждённый spool, сохранность существующего файла) добавлены к текущему Windows CI, но ещё не запускались. Не подтверждены компиляция новой версии, скорость передачи на реальной сети и загрузка настоящего сохранения. Номер пакета до отдельного версионирования остаётся 0.64.8.

Automatic Checkpoint Transfer — стабилизация: интервал 110 мс теперь применяется ко всем запросам скрытого клиента лобби, включая выдачу допуска, повторные проверки плана и переход, а не только к PREGET. Серверный лимит 12 запросов/с сохранён. CTest дополнен проверкой 300 запросов с детерминированным временем. Серверная регрессия campaign_catalog_wire_test.py использует синтетическое сохранение 131109 байт, два полных блока по 65536 байт и последний блок 37 байт, сверяет весь результат у хоста и гостя и проверяет отказ за границей файла. Локальный C++17 тест дескриптора и сборки порций, включая 256 блоков максимального файла 16 МиБ, выполнен с -Wall -Wextra -Werror -pedantic -O2: PASS. Git blob SHA заголовка 2f8022c52e1d2228a5e2657ef7a8868ae6ed2efa и актуального теста 2829b39846cf3a13512a6021af8fcd70aabdb643 совпали с проверенными файлами. Тест 300 запросов и расширенный TCP-сценарий добавлены, но не выполнены в этой сессии. Новая Windows сборка не запускалась. Ограничения времени (40 секунд передачи и срок release лобби) сохранены: на медленной сети крупный checkpoint может не успеть, а повторная попытка требует возврата к лобби. Пустая кампания по-прежнему требует ручного начала; совместное сюжетное вступление остаётся отдельной задачей.

## 0.65.0 — Cooperative Campaign

Новый режим автоматически запускает оригинальную сюжетную новую игру только у хоста, если именно текущая операция Create действительно создала новый локальный именованный сервер, подтверждённый PREPLAN имеет ревизию 0, а участник является хостом лобби и владельцем кампании. Worker проверяет CST_BOOT_NEW вместе с ролью lan_host и планом до сигнала готовности; неверный маркер либо конфликт с checkpoint отменяет переход. Гость без контрольной точки остаётся в главном меню: отдельное вступление автоматически не запускается. Продолжение кампании с опубликованной точкой использует PREGET и автоматическую загрузку, а продолжение без точки остаётся ручным. Хосту пока требуется вручную пройти вступление, сохранить стабильную точку и опубликовать её, затем выйти всем клиентам и повторно открыть лобби для продолжения. Общая заставка, отдельные сюжетные роли гостей, автоматическая публикация первой точки и вход в уже загруженный мир ещё не реализованы. Перезапуск сохраняется. Локальный C++17 тест модели успешно выполнен; новые Windows-регрессии не запускались. Сборочная цепочка теперь заканчивается cst650.py; новый пакет имеет идентификатор 0.65.0. Подробности и процедура проверки: COOPERATIVE_CAMPAIGN_0650.md.

## 0.65.1 — Shared Game Start

После готовности и входа из лобби хост новой кампании начинает оригинальную игру, а одобренные гости без checkpoint остаются в лобби и видят Waiting for host first save. Хост после вступления делает обычное именованное сохранение (например, `save cst_start`). Если bridge подключён, после завершения записи CST автоматически ставит это сохранение в очередь FIRSTCHECKPOINT. Сервер не позволяет первой автоматической публикацией заменить существующую контрольную точку. Гости опрашивают PREPLAN, получают файл через PREGET, подготавливают профиль и подтверждают допуск PRESEAL перед запуском. Повторно открывать лобби в этом сценарии не требуется. Гость ждёт до 9 минут, резервирование сервером ограничено 10 минутами; закрытие лобби отменяет ожидание. Если автоматическая постановка в очередь не удалась, сохраните ещё раз после подключения; если сама передача завершилась ошибкой, остаётся ручная публикация. Автоматическое создание сохранения, синхронизация вступления, отдельные сюжетные персонажи гостей и переключение без перезапуска не реализованы. Локальный C++17 тест модели успешно пройден; остальные новые тесты и Windows сборка не запускались. См. SHARED_GAME_START_0651.md.

## 0.65.2 — Cutscene Synchronization

В подключённом игровом сеансе CST наблюдает последнюю абсолютную скриптовую камеру OpenXRay, публикует состояние хоста и сравнивает его с локальной камерой в панели кампании. Сервер отклоняет изменения от гостей и устаревшие переходы; данные без обновлений истекают через пять секунд. Совпадение идентификатора камеры не означает совпадение времени анимации. Сами камеры, управление персонажем и сюжетные скрипты не изменяются. Короткие сцены между опросами могут быть пропущены; ожидающие первую точку в лобби гости не получают игровой поток камер. Локальный C++17 тест модели прошёл, хеши совпали с GitHub. Серверный TCP-тест зарегистрирован в CI, но не выполнен. Windows-сборка не запускалась. См. CUTSCENE_SYNC_0652.md.

### 0.65.2 — Camera Playback Integration

Экспериментальный просмотр скриптовой камеры хоста теперь подключён к CActorCameraManager. После входа в одну и ту же локацию гость может включить `cst_camera_follow on` и отключить `cst_camera_follow off`. По умолчанию выключено. Передаются положение, ориентация и FOV; собственная абсолютная камера имеет приоритет, при паузе или потере свежего состояния подмена не применяется. Сервер фильтрует положение камеры по совпадению карты. Не загружаются удалённые ресурсы и не запускаются сюжетные callback; точная синхронизация анимации, звука, NPC и вступления ещё отсутствует. Снимки передаются с существующим интервалом 750 мс, плавность пока не проверена. Локальный C++17 тест модели прошёл, SHA исходников совпали с GitHub. Новые TCP-регрессии зарегистрированы, но не выполнены. Windows-сборку не запускали. См. CUTSCENE_SYNC_0652.md.

## 0.65.3 — Shared Dialogue

CST наблюдает открытие и закрытие оригинального окна разговора, последнюю реплику NPC или хоста и идентификатор выбранного хостом ответа. Сервер принимает состояние только от хоста и передаёт его участникам на той же карте. В панели кампании отображается статус разговора, в консоли и журнале гостя — последняя полученная реплика с локальным переводом и ID выбранного ответа. Снимки передаются с номинальным интервалом 1,2 секунды, быстрые реплики могут пропускаться. Это режим наблюдения: гости не выполняют удалённые ответы, Lua-действия, награды и изменение квестов. Звук диалога ещё не синхронизируется; ожидающие первую точку в лобби не получают этот поток. Локальный C++17 тест модели пройден, SHA исходников совпали с GitHub. Серверная регрессия добавлена в Windows CI, но ещё не выполнена. См. SHARED_DIALOGUE_0653.md.

## 0.65.4 — Shared Quest Progression

Используется существующий серверный STORYSCAN/STORYREAD, без второго протокола квестов. Изменения штатного менеджера заданий запрашивают более раннюю сверку (не чаще раза в 250 мс, с обычной периодической сверкой 750 мс и прежним расписанием сетевой отправки). Панель кампании показывает число завершённых сюжетных заданий хоста и число заданий, для которых все участники на одной карте сообщили одинаковые известные состояния целей в полных журналах. Команда `cst_story progress` показывает состояние каждого сюжетного задания, количество совпадений, расхождений и недоступных журналов. Сторонние задания сохраняются в старом журнале. Это сверка наблюдаемого прогресса, а не автоматическое завершение заданий гостя: скрипты, награды и выдача заданий не воспроизводятся удалённо. При расхождениях остаётся восстановление с общей контрольной точки. Локальный C++17 тест модели пройден, точные SHA исходников совпали с GitHub. Тест сериализации существующего журнала добавлен в CTest, но пока не выполнен. Windows-сборку не запускали. См. SHARED_QUEST_PROGRESS_0654.md.

## 0.65.5 — Join in Progress

Гость может открыть существующее меню Cooperative / Join by IP при активной именованной кампании. Требуются совместимая версия, подключённый хост с загруженным миром, свободное место и опубликованная контрольная точка. Сервер резервирует место для одного входящего игрока и привязывает допуск к хосту и ревизии сохранения. Гость получает файл, проверяет его и подготавливает профиль; после PRESEAL может войти. Хост и сервер не перезапускаются, но технический перезапуск гостя сохраняется. Смена хоста или ревизии отменяет вход. При этом опубликованное сохранение может отставать от живого мира: точная синхронизация текущих квестов, NPC и независимых персонажей не гарантируется. Локальный C++17 тест модели допуска прошёл, SHA двух исходников совпали с GitHub. Серверная регрессия добавлена в CI, но ещё не выполнена. Windows-сборку не запускали. См. JOIN_IN_PROGRESS_0655.md.

## 0.66.0 — Campaign Stabilization

Исправлено зависание резервирования при входе в активную кампанию: до получения допуска место удерживается не более 60 секунд, после выдачи — 120 секунд; опросы не продлевают срок. Отмена освобождает резервирование даже до закрытия контрольного сокета. Локально повторно собраны и выполнены три C++17 регрессии: допуск и истечение срока, сравнение заданий, состояние диалогов. Все три прошли; SHA проверенных файлов совпали с GitHub. Для этого кандидата необходима полная Windows-сборка и последующее тестирование настоящей игры. Не считать успешную компиляцию подтверждением синхронного прохождения. Пошаговый план проверки: CAMPAIGN_STABILIZATION_0660.md.

## Получение и установка

1. В GitHub Actions выберите CST Windows alpha build, ветку cst/0.16.4-lan и оставьте закреплённый OpenXRay commit. Дождитесь успешного статуса самостоятельно. При ошибке не используйте частичный пакет.
2. После успешной сборки скачайте артефакт 0.66.0, извлеките внутренний CST-0.66.0-Windows-x64-EXPERIMENTAL.zip в отдельную папку. Сверьте SHA256 ZIP с файлом .sha256, затем проверьте содержимое по CSCE_MANIFEST.json (VERIFY_CSCE.ps1). Не отключайте защитные механизмы Windows.
3. Только после проверки скопируйте файлы пакета в отдельную совместимую тестовую установку; сохраните оригинальную конфигурацию. Запускайте `bin/xrEngine.exe`; bin должен находиться в корне игры. Если остался внешний CST_LAUNCHER.exe от старой версии, не используйте его. Не смешивайте DLL разных сборок.
4. На двух ПК используйте одинаковый архив и отдельные тестовые профили. Для LAN/Radmin VPN используйте адрес хоста и доверенную частную сеть. Не открывайте порт сервера в публичный интернет: необязательная политика доступа не шифрует соединения. Сначала протестируйте локальный режим, затем сетевой. Загружайте тестовые сохранения вручную.

## Диагностика

При ошибке запуска запишите версию CST, SHA исходников и OpenXRay из CSCE_MANIFEST.json, режим запуска и код ошибки. Для вылета сохраните соответствующий игровой лог из logs в используемом профиле cst_profiles/lan_host или lan_guest (или фактического app-data-root), сообщения сервера и последовательность действий. Не публикуйте полный дамп, IP, имена пользователей Windows, пути с личными данными и чужие сохранения без проверки и согласия. Не отправляйте файлы автоматически.

## Обязательные этапы допуска

- [ ] Все последовательные overlay, Windows x64, CTest и TCP/DLL тесты успешны.
- [ ] Установочный ZIP и проверка манифеста успешны.
- [ ] Оригинальный одиночный режим в отдельной копии запускается без CST.
- [ ] Два ПК: подключение, меню F9, переходы, переподключение, сохранения и перезапуск.
- [ ] Часовая сессия без блокирующего вылета или повреждения сохранения.
- [ ] Сверка сюжетных журналов, командного тайника, истории контрольных точек; никаких дубликатов.
- [ ] Проверка нагрузки в F9 / Network с указанием реальных результатов.
- [ ] Проверка прав распространения и необходимых лицензий OpenXRay/сторонних компонентов перед публичной публикацией.

Не закрывайте известные ограничения: индивидуальные сейвы не объединяются, нативные сюжетные скрипты и диалоги не синхронизируются полностью, замороженный тайник не разблокируется автоматически. Все флажки остаются неподтверждёнными до фактической проверки. Смотрите также STABILITY_TEST_PLAN.md.


Экспериментальный запуск выделенного мира описан в DEDICATED_WORLD_033.md. Он не подключает игроков и не является подтверждением работоспособного выделенного сервера.


Наблюдение нативных персонажей описано в NATIVE_COOPERATIVE_034.md. Реестр привязок не создаёт удалённых персонажей и не подтверждает единый мир.


Серверный каталог наблюдений описан в UNIFIED_ALIFE_035.md. Он не создаёт общую симуляцию сам по себе; исчезновение записи не разрешает нативное удаление NPC.


Сюжетная контрольная точка именованной кампании описана в COOPERATIVE_CAMPAIGN_036.md. Она не исполняет задания за игроков и не объединяет персонажей в сейве.


Метаданные совместных сохранений описаны в SHARED_SAVES_037.md. Не восстанавливают персонажей автоматически; храните резервную копию закрытой кампании.


Пункт Cooperative и окно настройки описаны в COOPERATIVE_MENU_038.md. Продолжение кампании требует ручной загрузки нужного сохранения. Обычные коммиты исходников больше не запускают сборку.


Список серверов описан в SERVER_BROWSER_039.md. Только явно заданные доверенные адреса; статус не гарантирует подключение. Обычные коммиты исходников больше не запускают сборку.


Нагрузочные метрики и локальный TCP-тест описаны в LARGE_SCALE_040.md. Четыре игровых соединения, остальные — запросы статуса; это не подтверждает вместимость 32 игроков.


Закрытый режим и права администратора описаны в SERVER_ADMIN_041.md. Не передавайте cst_access.local и коды доступа. Шифрования нет; только доверенная сеть.


Сначала дождитесь успешной сборки и выполните проверки из ARCHITECTURE_STABILIZATION_042.md. Последняя подтверждённая игровая сборка — 0.30.0. Не переходите к бете без проверки единого мира.


Для проверки генерации без компиляции вручную запустите workflow с source_only=true. Полная сборка: source_only=false. См. BUILD_STABILIZATION_0421.md.


Нативная идентичность и жизненный цикл визуальных моделей описаны в NATIVE_REPLICATION_043.md. Это не создание удалённых CActor. Проверьте двух реальных клиентов после ручной сборки.

## World Authority 0.44.0

- [ ] AUTHREAD reports consistent owner/map, epoch, revision and fresh environment on both peers.
- [ ] AUTHCOOP rejects guests and stale revisions; legacy COOPUPDATE advances revision.
- [ ] HIDE, map transition and host departure invalidate the authority scope. Native NPC simulation is still local; do not treat this as a dedicated world.

## NPC Lifecycle 0.45.0

- [ ] NPCINFO/NPCPAGE expose the same identities as the A-Life catalogue; verify two peers see identical revisions.
- [ ] Check online/offline, observed death, cross-map observations and duplicate quarantine.
- [ ] Verify missing entries survive incomplete scans, stale revisions are rejected, and history gaps require resnapshot.
- [ ] Compare actual NPC behavior in two clients; this is a read-only server observation journal, not native NPC spawning or centralized AI.

## Campaign Synchronization 0.46.0

- [ ] Verify the canonical campaign revision is unchanged by guest-only journal updates and changes on host progression.
- [ ] Verify duplicate ACKs are idempotent and stale or divergent ACKs are rejected; disconnect, HIDE and partial journals revoke acknowledgements.
- [ ] Run cst_story sync and cst_story ack <epoch> <revision> on two clients and verify console results.
- [ ] Confirm checkpoint anchor status is separate from the live journal. Quest execution, rewards, dialogue and native saves still require local progression or manual recovery.

## Character Persistence 0.47.0

- [ ] In a named campaign, capture each player's own complete inventory summary and fresh actor state with CHARSAVE / cst_story character save.
- [ ] Verify revisions, stale observations, identity isolation, partial inventory rejection, and disk error handling.
- [ ] Restart the server and reconnect in a different order; check that each participant reads only their own profile.
- [ ] Check that no native items, money, actor state or quest data are automatically applied. Metadata alone does not prevent native item duplication.

## Multiplayer Expansion 0.48.0

- [ ] Run the isolated replication_lab_wire_test.py against the compiled server; verify all 8/16/32 peer workloads and record measured RTTs.
- [ ] Verify map/radius filtering, nearest-peer caps, stale pose expiration, sequence rejection and slot cleanup.
- [ ] Confirm ordinary gameplay and named campaign sessions remain capped at four players; do not label synthetic peers as engine players.
- [ ] The replication lab must use 127.0.0.1 and a temporary directory, never a live campaign or public network.

## Beta Stabilization 0.49.0

- [ ] Verify the generated-source beta audit, source SHA and pinned OpenXRay SHA.
- [ ] Execute extended regressions for unloaded authority, life-state changes and pre-JOIN lab limits.
- [ ] Complete the full Windows build and actual two-PC gameplay checks before calling 0.64.8 a validated beta.
- [ ] Source-only reports do not certify runtime compatibility or gameplay.

## Cooperative Beta candidate 0.64.8

- [ ] Verify the archive using verify_beta_zip.py and trusted SHA-256 if available.
- [ ] In Cooperative Beta, test Check connection with a compatible server, an unavailable address, mismatched version, full server and persistence fault.
- [ ] Confirm direct-IP Join waits for a fresh compatible SERVERINFO result; it is not a reservation or authentication.
- [ ] Complete actual two-PC gameplay and save checks. See COOPERATIVE_BETA_050.md. The candidate is experimental until verified.

## 0.50.0 — Native cooperative menu revision

- [ ] Cooperative Beta opens an in-game page; no desktop setup or engine quit on entry.
- [ ] Change mode, edit fields, confirm/cancel, check server, Back/Esc, repeat navigation.
- [ ] Start restarts only after a successful check; native services start hidden; no external launcher is shipped.
- [ ] Verify Create, Continue and Join on a real Windows game installation. Native saved server browser added in 0.50.1.

## 0.50.1 — Native Menu UX

- [ ] Verify mode selection, Back/Esc, campaign and server paging, address save/remove and explicit clipboard paste.
- [ ] Check that leaving a pending check cannot start the game. Check profile restart on actual Windows gameplay. See NATIVE_MENU_UX_051.md.

## 0.50.2 — Native Server Browser

- [ ] Verify explicit saved endpoints, status, map, occupancy, ping, details, refresh, expiration and join recheck. Verify SDL clipboard on Windows. See NATIVE_SERVER_BROWSER_052.md.

## 0.50.3 — Cooperative Lobby

- [ ] F9 / Lobby after loading a level: R/U ready, host Enter release, G reopen. Test revision conflicts, loading, same-map checks, disconnect and rejoin. No automatic save load. See COOPERATIVE_LOBBY_053.md.

## 0.60.0 — Next Generation Cooperative

- [ ] Create idle named campaign in main menu, join from guest before loading a map, ready both, host release, enter independently. Verify cancellation, AUTH, server exit, revision and expiry. Confirm actual JOIN and load saves manually. See NEXT_GENERATION_060.md.

## 0.60.1 — Session Stabilization

- [ ] Verify explicit retry after disconnect, stale membership expiry, cancellation before commit, two simultaneous entrants, no quit until COMMIT_OK, and normal game launch. See SESSION_STABILIZATION_061.md.

## 0.61.0 — Seamless Session

- [ ] Verify first JOIN with a valid ticket, name mismatch, expired/reused ticket, outsider rejection, two simultaneous entrants and legacy JOIN after the transfer. Confirm isolated profile and actual gameplay manually. See SEAMLESS_SESSION_0610.md.

## 0.62.0 — Native Actor Lifecycle

- [ ] Verify life-state changes, hidden/stale observations, map transitions and same participant slot after reconnect. Confirm remote visual disappearance/reappearance and no save mutation. See NATIVE_ACTOR_LIFECYCLE_062.md.

## 0.63.0 — Native NPC Integration

- [ ] Join by IP with Native NPC sync OFF and ON, test same-map matched NPCs, unique bindings across two host revisions, ambiguous/absent/story NPC exclusions, loss of feed and map change. Verify no duplicate previews or unintended save changes. See NATIVE_NPC_INTEGRATION_063.md.

## 0.64.0 — Shared A-Life

- [ ] Native Join opens with NPC sync ON; test explicit OFF, reconnect and default ON after relaunch. Check same host cross-map census, suspension, online/offline transitions, squad links, partial/expired feed and same-map reload. See SHARED_ALIFE_064.md.

## 0.64.1 — World Convergence

- [ ] With disposable isolated profiles, test confirmed NPC health, idle, limited mutant life state and guarded adjacent offline graph correction. Check gaps, missing rows and excluded story NPCs. Confirm OFF disables the native menu experiments. See WORLD_CONVERGENCE_0641.md for the explicit pre-campaign gate.

## 0.64.2 — Native Entity Replication

- [ ] Use disposable isolated profiles; verify opt-in cycle, complete same-graph census, ordinary offline mutant creation, native switch online, no duplicate, and only tracked offline replica withdrawal. Confirm story/squad/online exclusions and OFF behavior. See NATIVE_ENTITY_REPLICATION_0642.md.

## 0.64.3 — AI Authority

- [ ] Verify hold only after two settled snapshots; route/hold exclusivity; restore local behavior after missing/ambiguous record, host loss, unload, revision gap and script takeover. Verify ordinary host behavior is unchanged. See AI_AUTHORITY_0643.md.

## 0.64.4 — Shared Combat

- [ ] Verify accepted host state transitions, duplicate and invalid snapshots, missing/ambiguous rows, same-map visibility, cursor gaps, unload and expiry; confirm guest health correction requires two consecutive observations. See SHARED_COMBAT_0644.md.

- [ ] F9 / Combat: same-map latest-four observation view, no events at baseline, stale cache expiry, invalid reply rejection, new scope after map change, and no new polls after closing the tab. Read-only; no hit attribution.

## 0.64.5 — Shared Squads

- [ ] Verify declared and observed roster counts, duplicate names, partial census, map transitions, stale revisions, host unload and same A IDs after compatible census. Inspect zone HUD. See SHARED_SQUADS_0645.md.

## 0.64.6 — Shared Environment

- [ ] Verify same-map time/weather correction after distinct host samples; stale bridge cache, pause, map/host change, no rewind; opt-in visual FX countdown and no replay; anomaly match/difference/uncertain HUD. See SHARED_ENVIRONMENT_0646.md.

## 0.64.7 — Shared Objects

- [ ] Verify two complete snapshots, competing reservations, cancellation owner, stale revision, incomplete feed, expiry, item change, player/host unload and diagnostic HUD. No native pickup or item grant. See SHARED_OBJECTS_0647.md.

## 0.64.8 — World Persistence

- [ ] Named disposable campaign: publish checkpoint, capture fresh host census, verify archive survives restart but never initializes live world, compare fresh observations, verify STALE after new checkpoint and rejection of corrupt archive. See WORLD_PERSISTENCE_0648.md.

## 0.66.0 — Native NPC convergence hotfix

- [ ] Use only xrEngine.exe → Cooperative, two isolated profiles loaded from one published checkpoint.
- [ ] Compare F9 host unmatched / guest-only keys / excluded counts. Guest-only is an observation of exact identity keys absent from the current host sample, not proof of extra spawned objects or authority to delete them.
- [ ] Verify stationary matched NPCs continue converging until within 0.45 m before managed idle. Test the native graph path when direct position correction is rejected at short distances; preserve graph/accessibility, script, lifecycle and player-clearance guards.
- [ ] Repeat on map transitions and after disconnect. Do not claim shared native spawning or a unified A-Life simulation from these changes.

No build requested. These corrections and added regression cases remain uncompiled and untested in actual gameplay.

## 0.66.0 — NPC identity and display names

Host snapshots now carry optional N + hex-encoded localized display-name bytes (up to 96 bytes, no control bytes). Existing records without N remain readable by the new parser; old clients are not guaranteed to read new records. Both clients and the server must use identical new package manifests. The existing native NPC mode can assign the host's displayed name to an already loaded guest inventory owner after two consecutive, uniquely bound, agreeing observations. Revalidation, same model, living ordinary NPC, matching section/group, and existing script/dialog/lifecycle guards remain mandatory. No change to native object IDs, shared character definitions, or server trader profiles. A fresh spawn may restore the local name until the next eligible reconciliation.

The F9 model mismatch count compares unique stable native identities independently of the model path. Duplicate identities with different visuals now block state confirmation rather than allowing a model to disambiguate them. Actual model switching is NOT implemented: live visual replacement can invalidate animations/physics; future implementation must use a validated native spawn/profile path. Names of story NPCs and missing/ambiguous objects are not overwritten. No rank, portrait, voice, or equipment synchronization is claimed by this patch.

Acceptance: use a common checkpoint and two identical packages; verify a different display name on the same uniquely identified ordinary NPC converges, including localized names; verify differently modeled and ambiguous objects remain unchanged and model mismatch is visible. Verify old snapshots without N, rejected malformed/oversize name data, and no mutations during dialogue. Compile and run regression tests only when explicitly requested. No build requested or gameplay test performed for this change.

## 0.66.0 — Shared character profile state

The optional P record extends the existing NPC detail snapshot with native template ID, selected specific-character ID, icon key, voice prefix, community index, rank and reputation. Icon and voice use bounded lossless hex encoding, not remote file loading. Legacy detail records and records containing only N are accepted by the new parser. Matching builds are mandatory for all participants. Metadata is captured from initialized native inventory owners. No arbitrary profile ID is loaded from the network.

For an already loaded ordinary NPC with the same unique native identity, model, template, specific-character ID, icon, voice and community, two consecutive agreeing host observations can correct rank and reputation using existing native inventory-owner setters. Recheck the live local entity and its registered online trader before applying. Story, ambiguous, busy, dead and mismatched NPCs remain excluded by the existing guards. No new profile selection, model swapping, voice or portrait override, community changes, or equipment synchronization is performed. F9 reports profile mismatches separately from model mismatches.

Acceptance: test matching-profile rank/reputation convergence, changes between host observations, distinct profiles with identical visuals, icon/voice mismatch, missing profile data, malformed profile records and disconnect. The player-facing goal is identical specific-character selection before native spawn; that spawn integration remains unimplemented. Source edits and additional regression cases only; no build requested and no compilation or gameplay validation performed.

## 0.66.0 — Experimental pre-online NPC profile convergence

The new spawn-profile catalogue is enabled only in an isolated managed guest with the existing experimental Entity Replication option, NPC Sync and valid mounted profile. It uses two consecutive fresh same-map host snapshots of an ordinary living NPC, with unique native name, same host ID and agreeing character metadata. Repeated revisions cannot renew the 3-second lease. Reset, host/map change, ambiguity, gaps, busy flags and expiry revoke eligibility. It does not persist grants in saves or use host runtime IDs to select a guest object.

At the native CALifeSwitchManager::add_online transition, before m_bOnline and Process_spawn, an existing offline human stalker with a unique matching section/name may use the host profile. The native method requires compatible template, community, squad, subgroup, installed specific-character IDs, matching icon/voice/model in local XML, and an existing mesh. It refuses story/spawn-story IDs, fixed-profile changes, random-forbidden variants, overridden current visuals, incompatible template class, different supplies, NPC config, terrain, dialogue setup or infinite-money flag. It preserves current money and inventory, uses the native setter for a compatible selected profile, then sets the native character name/rank/reputation. This is a conservative opt-in experiment, not full authoritative creation of missing human NPCs, squad replication, or all NPC models. It cannot correct initial online NPCs before the guest has received host samples; those need a later natural offline-to-online transition. No forced unload, respawn or live model replacement. Common host checkpoint is required, and matching dynamic names alone are not proof of identity across independently generated worlds.

Acceptance (not yet executed): build only after explicit authorization, run spawn_profile_catalogue CTest, then two clients from the same checkpoint using Native Cooperative. Enable experimental Entity Replication on the guest. Record profiles/model/name before and after a natural offline-to-online transition; verify host profile is used only for compatible ordinary stalkers; compare displayed identity, PDA, voice, equipment, save/reload and quest behavior. Verify safe fallback on absent/ambiguous/stale profiles, different scope, story NPCs and incompatible local XML. Watch for engine assertions or registry inconsistencies. No build request, compilation or real gameplay validation performed in this change.

## 0.66.0 — Shared NPC population comparison

The guest compares its complete native zone census with the current complete host census on the same map and graph. F9 reports host/guest human NPC counts, missing/extra/ambiguous human identity keys, missing/extra mutants and squads, and membership differences. A difference in online/offline visibility does not count as a missing or extra entity. The comparison is observational: the two snapshots are collected independently, and dynamic native names alone are not proof of persistent identity. The result expires after three seconds without a local census and resets on map/host change, incomplete host data or runtime reset. Inconsistent, incomplete or incompatible rosters are not classified as missing populations.

The native census also checks that a squad's member registry and each creature's group back-reference agree. Invalid links mark the census incomplete, preventing the existing complete-census entity creation/withdrawal path from using that sample. No new native human spawning, deletion or squad membership mutation is introduced. Existing experimental offline mutant replication remains guarded.

Acceptance (not executed): shared_population regression cases for online/offline visibility, missing and additional entities, conflicting names, squad membership mismatch, incomplete lists and graph/scope mismatch. In-game use two identical packages from a single host checkpoint, compare F9 on guest, walk NPCs in and out of render range and verify missing/extra counts do not change solely due to visibility. Verify full-roster availability and check for registry assertions. No build requested, compiled or played for this change.

## 0.66.0 — Experimental native human replication

Offline census rows can now carry R2 appearance metadata for dynamically created standalone ordinary human stalkers on an unloaded level. Capture uses the selected native specific-character ID without re-rolling it, alongside its model, display name, portrait, voice, community, rank and reputation. Legacy R rows remain readable, but new R2 rows require matching updated binaries. Story/spawn-story IDs, group or smart-terrain membership, attached objects, and overridden visuals are excluded from capture. The existing complete, graph-compatible, consecutive census checks and unique-name checks apply; human appearance must agree across both revisions. A locally observed compatible section/team is required and the factory checks installed XML, class, rank/reputation template constraints, model/mesh, icon and voice before allocating a local ID. No remote object ID is used as a local ID. Native registration selects the confirmed host profile, and the PDA/supply generation must reuse that selection instead of re-rolling. The temporary per-object override is cleared after synchronous supplies. Native supplies are generated locally from the selected profile; actual host item list, money, health and AI state are NOT copied. No automatic human withdrawal, no original object deletion, no squad or active-level human creation. The existing experimental Entity Replication guest setting, one mutation per scheduler pass and eight-creation cap remain. Dynamic names may still collide across independently generated worlds; use one host checkpoint. Missing human replication is deliberately limited to this subset; do not treat it as full population synchronization.

Acceptance (not performed): after explicit build authorization, run human_replication tests for R2 round-trip, legacy R records, rejection of malformed profiles, online/story/squad exclusions, repeated snapshot agreement and absence without withdrawal. In disposable two-client sessions sharing a host checkpoint, verify actual host-only standalone offline human appears once at an eligible graph vertex, native profile/visual/PDA/name match after entering its level, verify inventory initialization and save/reload, and ensure story/squad objects and ordinary solo mode remain unchanged. No build marker modified or build, compilation or gameplay test run for this change.

## 0.66.0 — Automatic native synchronization policy (supersedes earlier opt-in instructions)

Native Cooperative Join now always adds --native-npc --zone-reconcile --entity-replication internally, including a direct join, server-browser join and late join. Old helper join flags remain accepted for compatibility but no longer select the modes. The Join page has no Advanced settings / NPC Sync toggle. Host creation and resume retain the host world-relay plan; guest correction flags must never be applied to the host or ordinary solo play. Existing confirmation, managed-profile, graph and lifecycle guards remain mandatory. Names, compatible character profiles, native population reconciliation and associated diagnostics use these paths automatically. Optional diagnostics remain diagnostic only. This does not enable every historical standalone laboratory switch: separate inventory, door and older AI experiments still require integration into the managed policy rather than blindly enabling overlapping paths. No claim is made that every NPC, squad, inventory item or quest is fully replicated. Regression assertions updated; build and two-client gameplay tests not run. The build request marker was not modified.

## 0.66.0 — Common default player appearance and native actor migration

The internal worker now sets CST_OUTFIT=0 for both host and guest instead of selecting a different appearance by authority role. This selects the existing stock model actors\\stalker_neutral\\stalker_neutral_1.ogf in the remote presentation path. It does not install a new Scar asset or guarantee a particular face, change the locally controlled actor's outfit, or synchronize subsequent equipment changes. No external launcher is required. Existing focus-only name labels and team HUD remain available automatically; actual native PDA/map markers for remote players are not implemented.

The current STATE4/actor registry is a transport/lifecycle observation layer, not a remote CActor. The render proxy and custom player collision path do not register an independently controlled engine actor. Native actor migration must keep the original local actor as the only local/ASPLAYER-controlled story actor; CALifeGraphRegistry::update has a single m_actor pointer, and CActor::net_Spawn initializes actor-specific registries and local flags in the single-player engine. Never just spawn a second ASPLAYER actor. First implement a separately identified network-owned nonlocal game object and safe spawn/despawn without changing local actor, camera, PDA, story registries or save ownership. Then bind existing participant/incarnation to actual engine IDs; route replicated movement and animation through native objects, add transient nonserializable map markers tied to those IDs, and retire the visual proxy only after two-client validation. Shared inventory, outfits and quest interactions require separate integration. No build or gameplay verification performed for the common model change; no native actor creation or map marker functionality claimed.

## 0.66.0 — Native team map markers

Team roster positions now feed dedicated transient CMapLocation objects in the native map manager, using the existing Clear Sky mp_friend_location spot XML for green team dots on PDA level maps and the minimap. The dots are independent of render proxies, show CST-prefixed names in native hints, and are refreshed automatically for live remote participants. The minimap only displays peers on its own map; PDA level maps may show peers on other loaded map definitions. Markers are not saved, have no local ALife object or task association, do not use peer network IDs as object IDs, and do not allow normal map object click actions. Unavailable spot resources result in no markers rather than an XML assertion. Unloaded/dead/disconnected peers, invalid roster, session resets and stale local cache clear markers; existing party transport itself has a three-second cache/pose validity bound. No claim is made of instantaneous real-time tracking under network delays.

The native player migration is still pending. CActor::net_Spawn and CALifeGraphRegistry assume one local story actor. The new map locations are native UI objects, NOT independently controlled remote actors. Keep the existing player presentation and collision path until a separately identified transient native remote object can be spawned, moved and removed without touching the local actor, story registries, camera or saves. The first safe acceptance milestone is actual native remote object registration with distinct engine IDs; do not treat team markers as completing that milestone.

Regression cases added for marker selection, map changes, death, disconnect, invalid identity and expiry. After explicit build approval, verify both clients' markers, names, map transitions, quickload, UI reset and disconnect, as well as absence from saves and normal solo play. No compilation, gameplay test or build request was performed.

## 0.66.0 — Remote player lifetime boundary

The main-thread remote-player update now validates the complete bounded peer list before presenting it. Invalid or duplicate connection/binding identities and oversized peer lists are rejected. A separate local ownership registry distinguishes connection/binding/incarnation from local engine ID and instance; it rejects the local story actor ID, repeated ownership and IDs awaiting retirement. Tests model reconnect, map change, duplicate identities and ID reuse. The handle attachment API is groundwork for a native factory, not a factory itself: no actual native object is attached or destroyed by this patch. The existing render proxy remains the only remote 3D presentation. Named campaign team rosters now require a current matching actor registry observation, so legacy pose-only, hidden or stale actors cannot continue to appear as loaded on PDA/team views; unnamed legacy sessions retain compatibility. No build marker modified, compilation or gameplay verification performed. Next required milestone is an actual separately registered nonlocal engine object, verified through native object list with safe spawn/despawn and save exclusion before proxy retirement.

## 0.66.0 — Native player factory integration (unvalidated)

The managed host/guest frame loop now attempts a dedicated CstRemotePlayerObject for each current same-map living peer with a valid connection/binding/incarnation. Native objects use the configured local third-person mesh and existing pose stream. Each obtains a local ID from xrServer's allocator, with a separate ticket and a cap of six live/pending reservations. IDs are not copied from the network. A matching local object-list entry and reservation are required for updates and retirement. Retirement hides the object immediately and queues normal client-object destruction; the destructor releases the ticketed reservation after object-list unregister. Normal QuickLoad calls remove_objects before restart_simulator/clear_ids; remove_objects now marks transient nonlocal unsaved remote-player objects for destruction before the ordinary server cleanup. Reset invalidates remaining tickets. Factory failure keeps the original visual proxy and retries at a bounded interval; a successful native representation suppresses proxy rendering but retains the existing proxy-based aim/name/collision data. No console command or user setting is required for this managed-session path. Solo and unmanaged modes retain their previous behavior.

This is the first source-level active native object integration, not a fully playable second CActor. Remote objects deliberately have no local A-Life/server entity, physics shell, native collision, inventory, script binder, local input or story ownership. They are excluded from save/export, and ordinary game events are ignored. Current animation and positions remain pose-based; existing simulated collision is retained. The ID reservation, object-list insertion, rendering, destruction, quickload, map transition, disconnect, reconnect and fallback paths have not been compiled or run. Before enabling a release, verify one actual CstRemotePlayerObject per peer in Objects.net_Find with a separate local ID, no duplicated rendering, no stale reservations or collisions with ordinary IDs, successful save/quickload and unchanged solo mode. Watch for script/relcase callbacks that incorrectly assume a server entity exists. Added ownership detach regression assertions; build request marker unchanged, no build or tests executed.

## 0.66.0 — Native player body query and movement contact

CstRemotePlayerObject now maintains a private native CCF_Shape collision-query form composed of overlapping spheres for standing and crouched body poses. The shape is rebuilt only on stance change and destroyed with the object. The HUD teammate focus test uses the native shape if the registered object is visible and its local reservation still matches; otherwise it falls back to the existing proxy query. Existing world occlusion and distance constraints remain. The local actor's swept movement constraint now reads the registered native object's feet position and stance, falling back to the pose proxy if the native body is unavailable. It does not apply the native contact and fallback twice. Fixed Fbox field names to match the pinned OpenXRay API.

This is query geometry and local movement contact, not a fully simulated character physics shell. The private form is deliberately not inserted into the general engine collision space or used for ordinary server entity events. The remote object has no corresponding native server entity, AI ownership, inventory or interaction API yet. Do not claim that all game objects recognize the peer as a living CActor. Acceptance after explicit build approval: compare standing/crouching focus selection with wall occlusion; walk alongside and around peers and verify no duplicate contact; verify quickload, transitions and teardown; exercise the fallback without native registration. Source changes only; no build or runtime tests executed. Next: authoritative game-object interaction and physical representation with a valid transient server-side identity.

## 0.66.0 — Native Player Interaction: automatic environment observation

Native Cooperative Create and Resume now pass --interactions internally; Join passes --interactions --doors in addition to the existing automatic NPC/zone/entity modes. No user checkbox or console command is required. Solo is unchanged. The guest applies a door pose only from two consecutive distinct host observations of the same uniquely identified stationary non-story door, with matching duration and stable phase. Repeated revisions do not authorize a new correction; host/map change, gaps, ambiguous identity and stale observation invalidate confirmation. The native object is revalidated by its actual local object ID and fresh description immediately before anim_time_set. These corrections only synchronize a compatible paused animation pose; they do not activate scripts, locks, triggers, or authoritative door-use events. Boxes and zones remain observation-only. The guest cannot yet operate a door authoritatively on the host. Inventory transfer and ownership remain incomplete. Regression cases added for stable door snapshots and automatic menu flags; no compilation, test execution or gameplay verification. No build request.

## 0.66.0 — Native Player Equipment: bounded appearance selection

Managed cooperative actors now publish a recognized appearance slot based on their actual current native visual, rather than a fixed role-selected slot. The existing two-slot wire ABI is unchanged. Only the two already configured local meshes can be selected; case, slash and optional .ogf suffix differences are normalized. Missing or unknown meshes use slot zero (the common neutral fallback); this is not support for all outfits or a verified Scar mesh. No arbitrary network-provided asset path is loaded. On an appearance change the old native object is retired even if the new render proxy cannot be allocated. Existing native factory retries and fallback remain in place. Appearance updates are automatic in managed Cooperative sessions; solo is unaffected. Actual inventory, equipment ownership, item models in hands and all other costume meshes remain unimplemented by this change. Added regression source for recognized meshes, unavailable meshes and invalid paths. No build, compilation, test execution or in-game verification performed; build request marker unchanged. Next extend the versioned appearance protocol and validate local stock outfit definitions before enabling additional models.

## 0.66.0 — Extended Player Appearance

The new POSEACTOR3/STATE5 format carries a canonical appearance key together with the existing position, motion, connection binding and incarnation. Old STATE4/POSEACTOR2 and older C ABI functions remain available. The engine's new appearance ABI requires the updated matching bridge and server; old servers are not automatically negotiated. The receiver builds a local catalogue from configured default profiles, the local actor's default visual and installed actor_visual definitions. It resolves only recognised canonical keys against that catalogue, checks that the mesh exists locally, and falls back to the original two-slot appearance if the requested model is unsupported or absent. No arbitrary remote asset path is loaded or downloaded. Changes to the resolved model invalidate old proxy and native presentation ownership, including failures from the previous appearance, and reset pose interpolation on the wire. The local actor's own visual and inventory are not modified. No separate costume selection screen is added; the new path automatically follows the current actor visual in managed sessions. This expands model selection beyond the original two hard-coded slots but does not guarantee every stock/modded outfit has a compatible animated third-person mesh. Hands/held items, inventory and authoritative equipment ownership remain outside this change. Regression source extended for legacy/extended parsing, malformed keys, catalogue lookup, interpolation reset and unknown model fallback. No overlay execution, build, compilation, tests or gameplay verification performed. Build request marker unchanged. Next verify actual asset compatibility, then implement equipment attachments using local configuration and native object lifetime guards.

## 0.66.0 — Native Equipment Attachments (first visual-only stage)

POSEACTOR4/STATE6 extends the existing bounded presentation field with an optional @section suffix for one cosmetic attachment; the server retains POSEACTOR3/STATE5 mesh-only replies and the earlier legacy verbs. The current engine and bridge use the new stream together. The sender selects one enabled, actually attached item from the local actor's native attachment list, with deterministic section ordering. The receiving native remote object looks up that section in its own installed LTX configuration and requires visual, attach_bone_name, attach_angle_offset and attach_position_offset. It requires the bone and mesh to exist and finite local offsets. It then renders a cosmetic visual with the bone-local offset transformed by the remote actor's world matrix. Attachment changes and object destruction dispose of the previous visual. Missing configuration, missing bone or missing mesh suppresses the attachment; the legacy body-render proxy has no attachment rendering. This does not spawn inventory entities, grant items, synchronize ownership, item state, or implement arbitrary active items in hands. More than one simultaneous attachment and exact compatibility of any particular stock mesh are not yet established. Regression source covers bounded token parsing, mesh-only compatibility, attachment removal and malformed fields. No overlay execution, build, compilation, tests or gameplay verification performed. Build request marker unchanged. Next prioritize validation of the accumulated overlays and native factory before adding further features.

## 0.66.0 — Native Player Stabilization: reservation identity and include ordering

Static source review compared selected engine signatures and patch anchors against the pinned OpenXRay source. Native player handles now contain the local reservation ticket in addition to the local ID and instance address. A stale handle cannot match a new object merely because the allocator reused the same ID and address. The ticket sequence survives xrServer replacement within the process. Factory lookup, retirement, attachment and registry detach all require the matching ticket. Regression cases cover recycled IDs/addresses with different tickets. The native remote object explicitly includes its appearance validation header; offline human census capture and spawn-profile switch helpers are included after their engine dependencies. These are targeted source fixes, not a complete overlay replay or proof of compilation. Full overlay execution, native engine build, automated tests and two-client gameplay remain unverified. No build request was made. Do not treat the current candidate as release-ready until those checks pass.
