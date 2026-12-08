"""Translate displayed strings after the historical source overlays have run."""
from pathlib import Path

GUI = {
    "Game mode": "Режим игры", "Player name": "Позывной", "IPv4 address": "IPv4-адрес",
    "Host a game": "Создать игру", "Join a server": "Подключиться к серверу",
    "Local two-player test": "Два игрока на одном компьютере", "Single player": "Одиночная игра",
    "Server only": "Только сервер", "Co-op options": "Настройки совместной игры",
    "Player models and animations": "Модели и анимации игроков",
    "Host clock and weather (experimental)": "Время и погода хоста (эксперимент)",
    "NPC and mutant previews (experimental)": "Визуальные копии NPC и мутантов (эксперимент)",
    "Shared inventory lab (virtual items)": "Тестовый инвентарь с виртуальными предметами",
    "World interaction telemetry": "Сведения о взаимодействии с объектами",
    "Apply matching paused door animations (experimental)": "Положение остановленных дверей (эксперимент)",
    "Native NPC position sync (experimental; replaces previews)": "Позиции игровых NPC вместо копий (эксперимент)",
    "Host idle authority (experimental)": "Управление бездействующими NPC (эксперимент)",
    "NPC health sync (non-story, experimental)": "Здоровье несюжетных NPC (эксперимент)",
    "Mutant life-state sync (experimental)": "Синхронизация гибели мутантов (эксперимент)",
    "Host NPC conversation reservation": "Блокировка диалога с занятым у хоста NPC",
    "Offline A-Life graph movement (experimental)": "Перемещения A-Life вне карты (эксперимент)",
    "Travel together at level exits": "Совместный переход между локациями",
    "Host / Guest": "Хост и гость", "PLAY": "Играть", "Stop owned server": "Остановить сервер",
    "Open game folder": "Открыть папку игры",
    "Ready. Local test uses existing separate profiles.": "Для игры вдвоём на одном компьютере используются отдельные профили хоста и гостя.",
    "Missing executable: ": "Отсутствует файл ", "Launch failed. Windows error ": "Ошибка запуска Windows ",
    ". Check permissions and installation.": ". Проверьте права доступа и установку игры.",
    "Game launcher exited with error ": "Запуск игры завершился с кодом ",
    ". See its console.": ". Подробности в окне консоли.",
    "Server stopped. Check server console.": "Сервер остановлен. Подробности в его консоли.",
    "Stop the current server before changing address or host name.": "Чтобы изменить адрес или позывной хоста, сначала остановите сервер.",
    "Put CST_LAUNCHER.exe in the game folder, next to fsgame.ltx.": "Поместите CST_LAUNCHER.exe в папку игры рядом с fsgame.ltx.",
    "Single player started. Network disabled.": "Запущена одиночная игра.",
    "Host launched; Guest failed. Close the host before retrying.": "Хост запущен. Запуск гостя не удался. Закройте игру хоста и попробуйте снова.",
    "Two isolated profiles launched. Load the same map in both windows.": "Оба профиля запущены. Загрузите одну и ту же локацию в обоих окнах.",
    "Use an IPv4 address and a name of 1-48 Latin letters, digits, _ or -.": "Введите IPv4-адрес и позывной длиной от 1 до 48 знаков. Допустимы латинские буквы, цифры, дефис и подчёркивание.",
    "This experimental server has no authentication. Only bind to your own trusted private LAN address. Continue?":
        "Сервер не проверяет личность игроков. Используйте адрес своего компьютера в доверенной локальной сети. Запустить сервер?",
    "LAN server": "Сервер локальной сети",
    "Server started in a separate console.": "Сервер запущен в отдельном окне.",
    "Game launched. Load a save to connect.": "Игра запущена. Загрузите сохранение для подключения.",
    "Could not launch. Check game folder and permissions.": "Не удалось запустить игру. Проверьте папку игры и права доступа.",
    "Stop this server? Connected clients may lose their session.": "Остановить сервер? Подключённые игроки потеряют соединение.",
    "Stop server": "Остановка сервера", "Server stopped.": "Сервер остановлен.",
    "Launcher already open.": "Лаунчер уже открыт.",
}

WORKER = {
    "Cannot read fsgame.ltx": "Не удалось прочитать fsgame.ltx",
    "Cannot write profile file": "Не удалось записать файл профиля",
    "Invalid role": "Неизвестная роль игрока",
    "Expected exactly one $app_data_root$ in fsgame.ltx; original untouched": "В fsgame.ltx нужна одна строка $app_data_root$",
    "Cannot set child environment": "Не удалось задать параметры запуска",
    "Cannot locate launcher": "Не удалось определить путь к лаунчеру",
    "Usage: cst_launcher host|guest [IP] [--local] [--visual] [--prepare] [--world] [--living] [--inventory]":
        "Запуск: cst_launcher host|guest [IP] [--local] [--visual] [--prepare] [--world] [--living] [--inventory]",
    "Unknown argument or invalid IPv4 address": "Неизвестный параметр или неверный IPv4-адрес",
    "Invalid player name": "Недопустимый позывной",
    "Offline reconciliation requires isolated local profiles": "Для коррекции A-Life нужны отдельные локальные профили",
    "Native NPC sync requires isolated local profiles": "Для синхронизации NPC нужны отдельные локальные профили",
    "Interaction lab requires isolated local profiles": "Для проверки взаимодействий нужны отдельные локальные профили",
    "Local test must use loopback": "Для локального теста нужен адрес 127.0.0.1",
    "--world requires isolated local profiles": "Для --world нужны отдельные локальные профили",
    "--prepare requires --local": "Для --prepare нужен параметр --local",
    "Install launcher inside the game bin directory with the CST binaries and fsgame.ltx":
        "Проверьте установку CST, папку bin и файл fsgame.ltx в корне игры",
    "Profile already in use or not writable": "Профиль занят или недоступен для записи",
    "Cannot read environment": "Не удалось прочитать параметры запуска",
    "[CSCE] isolated profile: ": "[CSCE] Отдельный профиль: ",
    "CreateProcess failed, Win32 error ": "Ошибка запуска Windows ",
    "Engine requests administrator rights. Check the executable compatibility settings or start this trusted launcher with an authorized account.":
        "Движок запрашивает права администратора. Проверьте настройки совместимости исполняемого файла.",
    " | visuals=": " | модели игроков=",
}

def translate(path, mapping):
    path = Path(path)
    text = path.read_text(encoding="utf-8")
    for old, new in mapping.items():
        literal = '"' + old + '"'
        if text.count(literal) != (2 if old == "Invalid role" else 1):
            raise ValueError(f"{path}: unexpected string {old}")
        text = text.replace(literal, '"' + new + '"')
    path.write_text(text, encoding="utf-8")

translate("src/csce_gui.cpp", GUI)
translate("src/csce_launcher.cpp", WORKER)
