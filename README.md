# Lab: TCP ping-pong + chat with history

## Сборка
cmake -S . -B build && cmake --build build

## Запуск
./build/server 127.0.0.1 8080      # терминал 1
./build/client 127.0.0.1 8080      # терминал 2

## Протокол
Фрейм: "<длина_в_байтах>\n<payload>"

Команды:
- PING    → PONG
- HISTORY → все сообщения через '\n' одним фреймом
- QUIT    → BYE, сессия закрывается
- любой текст → OK, пишется в историю

## Состояния
Клиент: Start → Connecting → Connected → Sending ↔ Waiting → Processing → ...
Сервер: Start → Listening → Listened → Waiting ↔ Processing → Sending → ...

Переходы валидируются в change_state() / is_valid_transition().

## Обработка ошибок
- logic_error — невалидное состояние/переход
- invalid_argument — порт/IP
- length_error — фрейм больше kMaxMessageSize
- runtime_error — протокол/EOF
- system_error(errno, generic_category(), "call()") — сбой syscall

## Структура
src/, include/, CMakeLists.txt