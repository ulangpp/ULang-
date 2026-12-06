package main

import "fmt"

func fib(n int) int {
    if n <= 1 {
        return n
    }
    return fib(n-1) + fib(n-2)
}

func main() {
    result := fib(40)
    fmt.Printf("fib(40) = %d\n", result)
}
