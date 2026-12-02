# CI 01a–d. Локальная передача на ревью

> Уточнения после ревью RNG/SIM/NET, включая терминальный блокер и актуальный путь доступа к данным, описаны в [ревью CI 01b](ci-replay-contract-review.md).

Ветка `ci/modernize-msvc-replay-weekly` основана на `origin/main` `b3541b66e183c52e8fb082f993f02b1006db1865`. Владелец этапа MAIN, технический координатор GFX Architect. Приёмка Replay Check требует ревью RNG, SIM и NET. [Задача №149](https://github.com/prnnsn/GeneralsGameCode/issues/149)

| Этап | Коммит | Изменённые файлы |
| --- | --- | --- |
| 01b | `7ae590c3a44f8e305544a9003a419b90b9f0abad` | `CMakePresets.json`, `.github/workflows/ci.yml`, `.github/workflows/reusable-check-replays.yml` |
| 01a | `cafa50344e55faea1ffce016021fa0d8b2842d26` | `.github/workflows/ci.yml` |
| 01c | `0c91439502c0cef97ac45391450dfb81ea5ac38d` | `.github/workflows/reusable-build-toolchain.yml`, `.github/workflows/reusable-build-mingw.yml` |
| 01d | `7c936c5552305c6a25f61a3a7d21736b64316385` | `.github/workflows/weekly-release.yml` |

Перенос Replay Check предшествует удалению VC6 jobs, поэтому каждый коммит сохраняет разрешимые зависимости. Для точного HEAD и дерева ветки используйте `git rev-parse HEAD "HEAD^{tree}"`.

## GenCI

Каждая строка соответствует двум сборкам, по одной на игру. Первые шесть строк дают 12 поддерживаемых конфигураций MSVC Visual Studio 2022 x86. Явное решение владельца исключает MinGW и VC6 из активного GenCI. Исторические конфигурации и reusable workflow сохранены. [Решение MAIN](https://github.com/prnnsn/GeneralsGameCode/issues/149#issuecomment-7345882548)

| Пресет для Generals и GeneralsMD | Tools | Extras | CTest | Benchmarks | FFmpeg | Replay Check |
| --- | --- | --- | --- | --- | --- | --- |
| `win32` | Да | Да | Да | Сборка | — | Обе игры |
| `win32-profile` | Да | Да | Да | — | — | — |
| `win32-debug` | Да | Да | Да | — | — | — |
| `win32-vcpkg` | Да | Да | Да | — | Только GeneralsMD | — |
| `win32-vcpkg-profile` | Да | Да | Да | — | — | — |
| `win32-vcpkg-debug` | Да | Да | Да | — | — | — |
| `win32-releaselog` | Да | Да | Да | — | — | Обе игры |

`detect-changes` выбирает игры по путям. Общие изменения и ручной dispatch выбирают обе игры. `cleanup-ccache` ждёт MSVC Release, Release Logging и оставшуюся матрицу обеих игр. `fail-fast: false` сохранён в обеих MSVC-матрицах.

Тайм-аут активных jobs MSVC составляет 60 минут. Весь Replay Check сохраняет 15 минут, процесс игры сохраняет предел 10 минут. Предыдущая сборка GeneralsMD с vcpkg отработала 30 мин 9 сек, включая 20 мин 19 сек на configure, и была отменена на build. Время согласуется с прежним пределом 30 минут. Метаданные пока не позволяют установить причину отмены. [Job 141845351085](https://github.com/prnnsn/GeneralsGameCode/actions/runs/46417901882/job/141845351085)

## Replay Check

```text
detect-changes
  ├─ build-generals-release       → replaycheck-generals
  ├─ build-generals-releaselog    → replaycheck-generals-releaselog
  ├─ build-generalsmd-release     → replaycheck-generalsmd
  └─ build-generalsmd-releaselog  → replaycheck-generalsmd-releaselog
```

| Workflow и producer | Артефакт producer и имя download | Рабочий каталог consumer | EXE и вход |
| --- | --- | --- | --- |
| GenCI, `build-generals-release` | `Generals-win32+t+e` | `build/` | `generalsv.exe`, `GeneralsReplays/Generals/1.08` |
| GenCI, `build-generals-releaselog` | `Generals-win32-releaselog+t+e` | `build/` | `generalsv.exe`, тот же корпус |
| GenCI, `build-generalsmd-release` | `GeneralsMD-win32+t+e` | `build/` | `generalszh.exe`, `GeneralsReplays/GeneralsZH/1.04` |
| GenCI, `build-generalsmd-releaselog` | `GeneralsMD-win32-releaselog+t+e` | `build/` | `generalszh.exe`, тот же корпус |
| Weekly, `build-generals` | `Generals-win32+t` | `generals-win32-artifacts/` | `generals-weekly-YYYY-MM-DD.zip` |
| Weekly, `build-generalsmd` | `GeneralsMD-win32+t` | `generalsmd-win32-artifacts/` | `generalszh-weekly-YYYY-MM-DD.zip` |
| Weekly, `package` | `weekly-packages` | Корень workspace в `create-release` после checkout | Два ZIP предыдущих строк |

Для перечисленных Release-артефактов сборочный workflow собирает `.exe`, `.dll` и `.pdb` из `build/<preset>/Core/Release` и `build/<preset>/<game>/Release` в плоский артефакт. Replay Check загружает артефакт своего успешного producer из того же run. `win32-releaselog` наследует `win32`, использует Release и включает `RTS_DEBUG_LOGGING` и `RTS_DEBUG_CRASHING`.

Обе игры запускаются с `-jobs 4 -headless -replay *.rep`. Проверка требует EXE, непустой корпус, нулевой код завершения, совпадение имён всех реплеев с выводом игры и единственное итоговое сообщение о нуле ошибок. Пропущенный Replay Check или упавший producer не удовлетворяет критериям приёмки. Зафиксированный gitlink `4046a96c13c98decc1fd85dfe7f4a869fe602b65` содержит 6 реплеев Generals 1.08 и 10 реплеев Zero Hour 1.04, включая `!Golden Replay #1.rep`. [Дерево корпуса](https://github.com/TheSuperHackers/GeneralsReplays/tree/4046a96c13c98decc1fd85dfe7f4a869fe602b65)

Параметр `RTS_BUILD_OPTION_RETAIL_COMPATIBLE_GAME` остаётся `DEFAULT`. `cmake/config-retail.cmake` предупреждает о несовместимости retail CRC у современных компиляторов. Отдельно в диагностическом режиме оба `Recorder.cpp` проверяют поля версии, CRC EXE и INI в заголовке реплея. RNG, SIM и NET должны проверить результаты и отличить отказ при чтении заголовка от расхождения CRC симуляции и прочих отказов. Корпус, движок, правила CRC и replay CLI сохранены.

### Доступ к игровым данным

Аутентифицированный GitHub API для `prnnsn/GeneralsGameCode` показал 0 репозиторных Actions secrets, 0 environments и 0 записей для `gamedata-permanent-cache-v5`. Доступ к двум объектам R2 и распаковка на runner остаются непроверенными. При cache miss нужны `R2_ACCESS_KEY_ID`, `R2_SECRET_ACCESS_KEY` и `R2_ENDPOINT_URL`. Штатный путь сверяет существующие SHA-256 архивов и наличие непустых файлов из обоих архивов, включая базовые данные Generals для Zero Hour. Сохранение распакованных данных в Actions cache отключено. Код восстанавливает уже существующий кэш либо использует R2. [Правила доступа к кэшу GitHub Actions](https://docs.github.com/en/actions/reference/workflows-and-actions/dependency-caching#restrictions-for-accessing-a-cache)

## Weekly Release

`win32+t` использует обычный MSVC Release с инструментами и динамическим x86 CRT. Пресет включает отладочную информацию, а `cmake/compilers.cmake` включает выпуск linker PDB для Release. Упаковка проверяет x86 PE для EXE и DLL, наличие игры, World Builder, GUIEdit, ImagePacker, MapCacheBuilder, DebugWindow, ParticleEditor и WDump для Zero Hour вместе с PDB. W3DView исключён из списка обязательных файлов в соответствии с GFX 13f. Результат сохраняет плоскую структуру ZIP и включает доставленные EXE, DLL и PDB.

Ручной `workflow_dispatch` с `package_only=true` по умолчанию собирает обе версии и выдаёт `weekly-packages`, даже если после последнего тега нет изменений. Job упаковки имеет `contents: read`. Job публикации имеет `contents: write` и допускается только на default branch по расписанию либо при ручном `package_only=false`. Тег нового релиза указывает на SHA запуска. Имена ZIP и расписание сохранены. `build-historical.yml`, прежние пресеты и инструменты VC6 сохранены.

## Статическая проверка

- `actionlint 1.7.12` прошёл для семи workflow. Bash-блоки проверены синтаксическим разбором отдельно от actionlint. ShellCheck и Pyflakes в этот запуск не входили. [actionlint](https://github.com/rhysd/actionlint/releases/tag/v1.7.12)
- Предыдущая статическая проверка подтвердила 14 комбинаций, включая две MinGW, две новые сборки с диагностическим пресетом и четыре связи Replay Check. После смены политики из GenCI удалены только два вызова MinGW. Оставшиеся задания, зависимости, условия, флаги, имена и пути артефактов сохранены.
- Разобран синтаксис 21 блока PowerShell и 22 блоков Bash после подстановки заглушек для выражений GitHub. Тела блоков при проверке не исполнялись.
- GitHub API показал `main.protected=false`, отсутствие применимых branch rules и rulesets, а запрос classic protection с доступом администратора вернул 404. На момент проверки GitHub не показал требуемых status checks. PR №148 открыт с 84 коммитами, head `9234950374e2d5843a2306ace198c3b20a5c0d16`. [PR №148](https://github.com/prnnsn/GeneralsGameCode/pull/148)

## Проверка и интеграция после разрешения владельца

1. MAIN подтверждает право runner получать обе версии данных. Подходящий вариант при согласии владельца данных — read-only доступ к двум существующим объектам R2 через Actions secrets для доверенного запуска. RNG, SIM и NET сверяют корпус, критерии завершения и контракты retail CRC. GFX проверяет Win32 targets, флаги и состав Weekly.
2. После отдельного разрешения на публикацию владелец отправляет ветку через `origin` форка и открывает отдельный draft PR с Conventional Commit в заголовке. PR в `main` запускает GenCI и Validate Pull Request. У Weekly есть ручной запуск и расписание на default branch. Для ручной проверки подходит `package_only=true`.
3. Зафиксировать SHA и run ID и принять 12 исходных сборок MSVC, две диагностические, четыре завершённых Replay Check и фактическую обработку 6/10 реплеев в каждом режиме. При отказе сохранить вывод и локализовать ошибку. Любое расхождение CRC в обязательной проверке блокирует приёмку и передаётся RNG/SIM/NET.
4. Запустить Weekly в режиме упаковки. Скачать оба ZIP, сверить EXE, DLL, инструменты, PDB и x86 ABI. Проверить DLL imports, наличие подходящего Visual C++ Redistributable x86 и игровых зависимостей на целевой системе. Подтвердить соответствие PDB бинарникам и отсутствие действий публикации и тегирования в run.
5. После приёмки CI 01 и отдельного разрешения на интеграцию проверить diff и обычный GenCI для интеграционного кандидата PR №148 на обновлённой базе. Владелец и MAIN отдельно решают применимость текущего валидатора к историческому заголовку и коммитам PR №148. Исходные 84 коммита сохраняются.
6. Для отката CI вернуть коммиты этапов в обратном порядке на отдельной ветке после разрешения владельца. Replay и GenCI откатывать вместе либо сначала вернуть VC6 producers, затем прежние зависимости Replay Check.
