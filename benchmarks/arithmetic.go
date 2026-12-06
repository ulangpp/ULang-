package main

import "fmt"

func compute() int {
    a := 100 + 200 + 300
    b := a * 2
    c := b / 4
    d := c - 50
    e := d * 8
    f := e + 1000
    g := f / 10
    h := g * 5
    i := h - 250
    j := i + 1000
    k := j * 2
    l := k / 8
    m := l + 500
    n := m * 3
    o := n / 6
    p := o + 100
    q := p * 4
    r := q / 8
    s := r + 50
    t := s * 2
    u := t / 10
    v := u + 200
    w := v * 3
    x := w / 9
    y := x + 100
    z := y * 5
    result := z / 25
    return result
}

func main() {
    total := 0
    for i := 0; i < 100000; i++ {
        total += compute()
    }
    fmt.Printf("Result: %d\n", total)
}
