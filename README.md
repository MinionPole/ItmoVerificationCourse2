# Лабораторная № 2 — HuffmanTop, вариант 335124

Версия материалов: 3. Идентификатор и контрольные суммы — в `artifact.json`.

1. [Запуск Dev Container и работа в VS Code](docs/huffman/devcontainer.md); [среда и статус её проверки](docs/huffman/runtime.md).
2. [Задание](docs/huffman/assignment-2.md) и [схемы DUT](docs/huffman/architecture.md).
3. `make doctor`, затем `make run` — проверка среды и короткий RAM smoke.
4. [Упаковка входов и длина результата](docs/huffman/data-format.md).
5. [Оформление отчёта](docs/lab-report-guide.md) и [шаблон проблемы](report-template.md).

`make run` проверяет только запись/чтение RAM. Остальные тесты и эталон нужно разработать самостоятельно. Образ, проверенная среда и SHA-256 библиотеки указаны в `artifact.json`; наличие Dockerfile само по себе не подтверждает совместимость библиотеки с контейнером.
