# bloody-web

[English](../README.md) | **Русский**

**Кроссплатформенная (macOS, Linux, Windows) среда выполнения десктопных веб-приложений на Blood `0.0.26` — возможности на этапе компиляции, горячие пути без аллокаций, компактные нативные бинарники и гибридная интеграция с `blood-ui` / `bloody-metal`.**

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../LICENSE)

`bloody-web` — альтернатива Tauri, Wails и Electron с чистой архитектурой, написанная на Blood `0.0.26`. Фронтенд использует любой стандартный веб-стек (React, Vue, Svelte, Solid, Vanilla TS/HTML) и отображается системным WebView ОС (`WKWebView`, `WebKit2GTK 4.1`, `WebView2`), а бэкенд работает на скомпилированном Blood с линейной безопасностью дескрипторов (`linear struct`), алгебраическими эффектами (`service`/`layer`) и проверкой возможностей на этапе компиляции (`needs` + манифест `caps`/`Grant`).

> [!NOTE]
> **Статус публикации:** сейчас `bloody-web` доступен только из исходников на GitHub и **пока не опубликован** во внешних пакетных реестрах и каталогах (`npm`-пакеты `@bloody-web/api`, `@bloody-web/cli`, `create-bloody-web`; релизные теги GitHub Releases / `blood.so`; Homebrew tap; Arch AUR; WinGet / Scoop / Chocolatey; NixOS FlakeHub / nixpkgs; Flathub / Snapcraft; SchemaStore; GitHub Marketplace). До первого публичного релиза клонируйте репозиторий, подключайте `sdk/` и `packages/cli/` локально через `file:` в `package.json` или собирайте напрямую через `blood`.

## Индекс документации

| Документ | Описание |
| --- | --- |
| [docs/getting-started.md](../docs/getting-started.md) | Установка Blood, создание проекта, цикл разработки и первая сборка |
| [docs/configuration.md](../docs/configuration.md) | Схема `bloody-web.json`: окна, безопасность, сборка, плагины |
| [docs/ipc-and-capabilities.md](../docs/ipc-and-capabilities.md) | Каналы JSON-RPC и бинарного IPC, `CommandRegistry`, ACL/CSP и возможности |
| [docs/plugins.md](../docs/plugins.md) | Встроенные пакеты плагинов, контракты service/layer/stub и матрица возможностей |
| [docs/frontends.md](../docs/frontends.md) | Руководство по подключению Vanilla TS, React 19, Vue 3, Svelte 5, SolidJS, Nuxt 4, SvelteKit, Next.js, Astro, Angular, Qwik, HTMX и WASM/Trunk |
| [docs/packaging-and-distribution.md](../docs/packaging-and-distribution.md) | Полный цикл упаковки и распространения: macOS, Linux, Windows, Homebrew, Docker, GitHub Action, npm OIDC, `blood pkg`/`blood.so` |
| [docs/migration-from-tauri.md](../docs/migration-from-tauri.md) | Сравнительная шпаргалка миграции с Tauri v2 и измеренные преимущества по размеру и IPC |
| [docs/ARCHITECTURE.md](../docs/ARCHITECTURE.md) | Границы архитектуры, контракт `bw_abi.h`, двухканальный IPC, модель возможностей, платформенные шимы |
| [docs/benchmarks.md](../docs/benchmarks.md) | Измеренный отчёт бенчмарков на Apple Silicon, методология и справочные сравнения |
| [docs/upgrading.md](../docs/upgrading.md) | Порядок обновления тулчейна Blood и чек-лист миграции v0.1 → v1.0.0 |
| [docs/PLAN.md](../docs/PLAN.md) | Дорожная карта фаз 0–8 и контрольные проверки волн |
| [CHANGELOG.md](../CHANGELOG.md) | История релизов в формате Keep a Changelog |
| [SECURITY.md](../SECURITY.md) | Границы безопасности и порядок сообщения об уязвимостях |

## Обзор архитектуры

- **Ядро без UI (headless), `web_core/`** — чистый Blood с `caps: []` и без FFI: типизированные ошибки, модели окон, потоковый JSON-RPC роутер (`std.json.Cursor`), 16-байтовый бинарный кодек IPC-кадров, реестр ассетов с вариантами `std.compress`, ACL для CSP/источников/путей, шина событий и сервис `WebView` с чистым Blood-стабом `WebViewStub`.
- **Нативный хост (`web_host/`)** — плоский C23 ABI в `web_host/native/bw_abi.h` (символы `bw_*`) поверх Objective-C ARC (`bw_macos.m`), GTK3 + WebKit2GTK 4.1 (`bw_linux.c`) и чистого C23 COM WebView2 (`bw_windows.c`). Непрозрачные дескрипторы `u64` обёрнуты в линейные структуры (`WebWindow`) с очисткой через `defer`/`errdefer` и слоем `WebHostLive`.
- **Плагины возможностей (`web_plugins/*`)** — отдельные пакеты рабочего пространства с явными `caps` в манифесте, контрактами `service`, слоями `Live` и детерминированными чистыми Blood-стабами `Stub` для тестов без UI (headless) в CI.
- **Гибридная интеграция (`web_hybrid/`)** — дочерние WebView-оверлеи, встраиваемые в нативные родительские представления `NSView` / `GtkFixed` / `HWND` для вьюпортов `blood-ui` и `bloody-metal`.
- **Инструменты разработчика (`cli/`, `sdk/`, `templates/`)** — Blood CLI для `init`/`dev`/`build`/`codegen`, планировщики упаковки и проверки подписанных обновлений; строгий TypeScript SDK без зависимостей; шаблоны Vite для React, Vue 3, Svelte 5, SolidJS и Vanilla TypeScript.
- **Бенчмарки (`bench/`)** — автономный набор тестов на Python 3 вне `workspace.blood`; измеряет реальный размер локального бинарника, время тестов и микробенчмарки IPC.

### Пакеты рабочего пространства

| Путь | В workspace | Назначение |
| --- | :---: | --- |
| `web_core/` | Да | Строго чистое Blood-ядро без UI (headless): типы, ошибки, IPC, бинарные кадры, ACL/CSP, ассеты, события, сервис `WebView` + `WebViewStub` (`caps: []`, без FFI) |
| `web_host/` | Да | Хост системного WebView за плоским C23 `bw_abi.h`, шимы macOS/Linux/Windows, линейный `WebWindow`, слой `WebHostLive` |
| `web_hybrid/` | Да | Типы гибридного дочернего WebView-оверлея, маршрутизация попаданий, сервис `HybridOverlay` + стаб для привязки к нативному представлению |
| `web_plugins/web_fs/` | Да | Плагин файловой системы с ограничениями (`caps: [.Fs]`), политикой путей, сервисом `ScopedFs`, слоями live и stub |
| `web_plugins/web_store/` | Да | Плагин постоянного хранилища ключ-значение (`caps: [.Fs]`) с проверкой ключей/значений и стабом |
| `web_plugins/web_desktop/` | Да | Контракты диалогов, буфера обмена, уведомлений и трея с платформенным порталом и стабом (`caps: []`) |
| `web_plugins/web_shell/` | Да | Плагин ограниченного запуска процессов и безопасного HTTP (`caps: [.Process, .Net]`) с политикой делегирования TLS ОС |
| `cli/` | Да | CLI `bloody-web` (`init`, `dev`, `build`, `codegen`), планировщики macOS `.app`/`.dmg`, Linux `.deb`/AppImage, Windows WiX/NSIS, подписанный Ed25519 апдейтер |
| `sdk/` | Нет | Строгий TypeScript SDK `@bloody-web/api`: JSON-RPC клиент, бинарный кодек кадров, мост событий, управление окном |
| `templates/` | Нет | Минимальные Vite-шаблоны со строгим CSP: `react/`, `vue/`, `svelte/`, `solid/`, `vanilla/` |
| `examples/hello_mac/` | Да | Пример для macOS со встроенными HTML/CSS/JS, отдаваемыми через `bloody://localhost`, и живым IPC `ping` |
| `bench/` | Нет | Воспроизводимый запуск бенчмарков (`bench/run.py`), режимы quick/full, отчёты Markdown/JSON вне workspace |

## Измеренные показатели бенчмарков

Быстрый запуск на этой машине (`python3 bench/run.py --quick --markdown`): Apple M4 (10 ядер, 16 ГиБ ОЗУ), macOS Darwin 27.2.1 arm64, Blood `0.0.26`.

| Метрика | Метка | Измеренное значение |
| --- | --- | --- |
| Сырой бинарник `examples/hello_mac` | measured | 207 262 байта (202,40 КиБ) |
| Стрипнутый бинарник `examples/hello_mac` | measured | 206 296 байт (201,46 КиБ) |
| Время release-сборки | measured | 1565,15 мс |
| Набор тестов `web_core` | measured | 47 пройдено / 47, 0 ошибок; медиана 500,156 мс |
| Разбор JSON-RPC ping | measured | 65,763 нс/оп медиана, p95 65,881 нс; 0 аллокаций/оп |
| Диспетчеризация JSON-RPC ping | measured | 91,334 нс/оп медиана, p95 92,000 нс; 2 аллокации/оп, 96 Б/оп |
| Декодирование заголовка бинарного кадра (16 Б) | measured | 1,699 нс/оп медиана, p95 1,771 нс; 0 аллокаций/оп |
| Пиковый RSS чистого Blood-харнесса | measured | 1,95 МиБ (2 048 000 байт) |

Справочные значения — ориентировочные опубликованные/community-диапазоны; они **не** измерялись на этом хосте. Измерена только строка `bloody-web` выше.

| Фреймворк | Метка | Размер бинарника | Потребление памяти |
| --- | --- | --- | --- |
| `bloody-web` | measured | сырой 202,40 КиБ / stripped 201,46 КиБ | 1,95 МиБ пиковый RSS (чистый Blood-харнесс; без GUI) |
| Tauri v2 | reference | ~2,5–10 МиБ (зависит от платформы/сборки) | ~40–120 МиБ RSS (зависит от helper-процессов WebView ОС) |
| Wails v2 | reference | ~4–15 МиБ (Go runtime + привязки) | ~60–180 МиБ RSS (зависит от helper-процессов WebView ОС) |
| Electron | reference | ~80–200+ МиБ (встроенный Chromium) | ~120–400+ МиБ RSS (многопроцессный Chromium) |

Полная методология, оговорки и объяснение, почему справочные строки дают лишь порядок величины, а не сравнение на одной машине, — в [docs/benchmarks.md](../docs/benchmarks.md) и [bench/README.md](../bench/README.md).

## Быстрый старт

Требования: Blood `0.0.26` в `PATH` (стандартный путь установки `~/.blood/bin`), компилятор C23/Objective-C и библиотеки разработки системного WebView для нативной сборки (Cocoa/WebKit на macOS, GTK3 + WebKit2GTK 4.1 на Linux, WebView2 на Windows).

```sh
export PATH="$HOME/.blood/bin:$PATH"

# Тесты ядра без UI (headless)
blood test web_core --release

# Сборка примера macOS со встроенными ассетами
blood build example_hello_mac.main --opt z --lto thin -o build/hello_mac

# Сборка CLI
blood build cli.main -o build/bloody-web

# Отчёт бенчмарков
python3 bench/run.py --quick --markdown
```

## Контрольная проверка

```sh
export PATH="$HOME/.blood/bin:$PATH"
./scripts/check-comments.sh
clang -fsyntax-only -std=c23 -fobjc-arc -O3 -Wall -Wextra -Iweb_host/native web_host/native/*.m
blood check && blood lint && blood test
```

Для изменений в SDK:

```sh
cd sdk && npm install && npm run typecheck && npm test
```

## Git-хуки

```sh
git config --local core.hooksPath .githooks
```

Хуки проверяют правило «1–3 строки английского комментария `//` в начале файла», отсутствие строчных комментариев, синтаксис C23/Obj-C, `blood check && blood lint`, опционально `gitleaks`, отсутствие домашних путей и Conventional Commits без AI-атрибуции.

## Политика проекта

Полный список руководств — в [Индексе документации](#индекс-документации) выше; история релизов — в [CHANGELOG.md](../CHANGELOG.md), границы безопасности и порядок сообщения об уязвимостях — в [SECURITY.md](../SECURITY.md).
