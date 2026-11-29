#!/bin/bash
set -e
cd "$(dirname "$0")"
make

fail() {
    echo "FAIL: $1"
    exit 1
}

expect() {
    local name="$1"
    local input="$2"
    local needle="$3"
    local bin="$4"
    local out
    out=$(printf '%s\n' "$input" | "./$bin")
    printf '%s\n' "$out" | grep -F -q -- "$needle" || fail "$name, ждали '$needle', получили: $out"
    echo "ok  $name"
}

expect "prog1 нод 48 18" "1 48 18" "нод: 6" prog1
expect "prog1 нод 17 13" "1 17 13" "нод: 1" prog1
expect "prog1 нод 100 25" "1 100 25" "нод: 25" prog1
expect "prog1 нод 7 7" "1 7 7" "нод: 7" prog1
expect "prog1 пи k=1 лейбниц" "2 1" "пи: 4.000000" prog1
expect "prog1 команда 0 не переключает" "0" "переключение есть только в программе 2" prog1

expect "prog2 та же нод" "1 48 18" "нод: 6" prog2
expect "prog2 пи k=1 до переключения" "2 1" "пи: 4.000000" prog2

out=$(printf '0\n1 48 18\n2 1\n' | ./prog2)
printf '%s\n' "$out" | grep -F -q "сейчас реализация 2" || fail "переключение"
printf '%s\n' "$out" | grep -F -q "нод: 6" || fail "нод после переключения"
printf '%s\n' "$out" | grep -F -q "пи: 2.666667" || fail "пи Валлиса k=1, получили: $out"
echo "ok  prog2 команда 0 меняет реализацию"

# длинный ряд: обе формулы должны подойти к 3.14, но не обязаны совпасть
for bin in prog1 prog2; do
    val=$(printf '2 20000\n' | "./$bin" | awk '/^пи: /{print $2}')
    awk -v v="$val" 'BEGIN{ if (v < 3.13 || v > 3.15) exit 1 }' || fail "$bin пи далеко от 3.14: $val"
    echo "ok  $bin пи(20000) = $val"
done

echo "все тесты прошли"
