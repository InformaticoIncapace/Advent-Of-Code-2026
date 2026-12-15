![C](https://img.shields.io/badge/Language-C-00599C?style=flat&logo=c&logoColor=white)
![Build](https://img.shields.io/badge/Build-GNU_Make-427819?style=flat&logo=gnu&logoColor=white)
![Stars](https://img.shields.io/badge/Stars-24%20⭐-yellow)
![Latest commit](https://img.shields.io/github/last-commit/InformaticoIncapace/Advent-Of-Code-2026?style=flat)
![Repo size](https://img.shields.io/github/repo-size/InformaticoIncapace/Advent-Of-Code-2026?style=flat)

# 🎄 Advent of Code 2026

Personal solutions for **[Advent of Code 2026](https://adventofcode.com/)** written in **C**.

Focused on low-level fundamentals: manual memory management (`malloc`, `realloc`, `free`), pointer arithmetic, and a clean modular structure managed with `Makefile`.

---

## ⭐ Progress

| Day | Puzzle | Part 1 | Part 2 | Solution |
| :---: | --- | :---: | :---: | --- |
| `01` | Dusty Shed | ⭐ | ⭐ | [`Day-1/src/main.c`](Day-1/src/main.c) |
| `02` | Fulminating Farmland | ⭐ | ⭐ | [`Day-2/src/main.c`](Day-2/src/main.c) |
| `03` | Foggy Forest | ⭐ | ⭐ | [`Day-3/src/main.c`](Day-3/src/main.c) |
| `04` | Perilous Pier | ⭐ | ⭐ | [`Day-4/src/main.c`](Day-4/src/main.c) |
| `05` | Rhythmic Factory | ⭐ | ⭐ | [`Day-5/src/main.c`](Day-5/src/main.c) |
| `06` | Obscured Airfield | ⭐ | ⭐ | [`Day-6/src/main.c`](Day-6/src/main.c) |
| `07` | Lava Flows | ⭐ | ⭐ | [`Day-7/src/main.c`](Day-7/src/main.c) |
| `08` | Word Pass | ⭐ | ⭐ | [`Day-8/src/main.c`](Day-8/src/main.c) |
| `09` | Peaceful Parlor | ⭐ | ⭐ | [`Day-9/src/main.c`](Day-9/src/main.c) |
| `10` | Icy Expanse | ⭐ | ⭐ | [`Day-10/src/main.c`](Day-10/src/main.c) |
| `11` | Sprawling Warehouse | ⭐ | ⭐ | [`Day-11/src/main.c`](Day-11/src/main.c) |
| `12` | Unfathomable Workshop | ⭐ | ⭐ | [`Day-12/src/main.c`](Day-12/src/main.c) |

---

## 🛠️ Requirements

- C Compiler (`gcc` or `clang`)
- [GNU Make](https://www.gnu.org/software/make/)
- Git

---

## 🚀 Building & Running

### 1. Clone the repository

```bash
git clone [https://github.com/InformaticoIncapace/Advent-Of-Code-2026.git](https://github.com/InformaticoIncapace/Advent-Of-Code-2026.git)
cd Advent-Of-Code-2026

```

### 2. Add your puzzle input


Personal puzzle inputs are excluded from this repository. Download your input from Advent of Code and place it inside the corresponding day's directory as `input.txt` (e.g. `Day-1/input.txt`).

### 3. Compile and run

Move into the desired day folder and build using `make`:

```bash
cd Day-1
make
./build/main

```

> On Windows, run `.\build\main.exe` instead.

---

## 📁 Repository Structure

Each day is structured as a standalone C project with its own `Makefile` and directories.

```text
Advent-Of-Code-2026/
├── Day-1/
│   ├── build/          # Compiled binaries (ignored by Git)
│   ├── include/        # Header files
│   ├── src/
│   │   └── main.c
│   ├── Makefile
│   └── README.md
├── Day-2/
│   ├── build/
│   ├── include/
│   ├── src/
│   │   └── main.c
│   ├── Makefile
│   └── README.md
├── .gitignore
└── README.md

```

---

## 📝 Notes

* Per [Advent of Code guidelines](https://www.google.com/search?q=https://adventofcode.com/about%23faq_copying), personal `input.txt` files are excluded via `.gitignore` and are not committed to the repository.
* All solutions rely exclusively on the C standard library (`stdio.h`, `stdlib.h`).
