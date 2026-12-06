#include <iostream>

int compute() {
    int a = 100 + 200 + 300;
    int b = a * 2;
    int c = b / 4;
    int d = c - 50;
    int e = d * 8;
    int f = e + 1000;
    int g = f / 10;
    int h = g * 5;
    int i = h - 250;
    int j = i + 1000;
    int k = j * 2;
    int l = k / 8;
    int m = l + 500;
    int n = m * 3;
    int o = n / 6;
    int p = o + 100;
    int q = p * 4;
    int r = q / 8;
    int s = r + 50;
    int t = s * 2;
    int u = t / 10;
    int v = u + 200;
    int w = v * 3;
    int x = w / 9;
    int y = x + 100;
    int z = y * 5;
    int result = z / 25;
    return result;
}

int main() {
    int total = 0;
    for (int i = 0; i < 100000; ++i) {
        total += compute();
    }
    std::cout << "Result: " << total << std::endl;
    return 0;
}
