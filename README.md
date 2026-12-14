# Merging hospital departments' waiting lists

A small Windows app where each hospital department keeps its waiting list in a **binomial heap**. When two departments combine, their lists merge in O(log n), and the most urgent patient is always called first.

Written in C++17 with [Dear ImGui](https://github.com/ocornut/imgui). The heap is written from scratch in [src/BinomialHeap.h](src/BinomialHeap.h).

## Build and run

You need `g++` from [MSYS2](https://www.msys2.org) (UCRT64) on your PATH. ImGui is already in `third_party`.

```powershell
.\build.bat
.\HospitalQueue.exe
```

In VS Code, press `Ctrl+Shift+B` to build. "Build and run" and "Test" are under Terminal > Run Task.

To run the tests:

```powershell
.\build.bat test
```

## Using the app

- **Add patient** puts someone in the selected department. Level 1 is the most urgent, 5 the least.
- **Call patient** removes the most urgent patient. Equal levels are first come, first served.
- **Click a patient** in the heap or the list to change their level or remove them.
- **Merge** brings another department into this one and shows each step.
- **Show list** switches between the trees and a table. Large heaps shrink to fit and show only triage levels.

Data is saved in `patients.txt` next to the app after every change. Delete that file to start again with the sample patients.

## How it works

A binomial heap is a list of trees. A tree of order k, written Bk, holds exactly 2^k patients, and every parent is more urgent than its children. There is at most one tree of each order, so the trees match the binary digits of the patient count: 5 patients = 101 = B2 + B0.

Merging works like binary addition. Two trees of the same order link into one of the next order, like a carry:

```
  101   5 patients   B2 + B0
+ 011   3 patients   B1 + B0
-----
 1000   8 patients   B3       (3 carries = 3 links)
```

| Action | Heap operation | Cost |
|---|---|---|
| Add patient | insert | O(log n) |
| See who is next | find-min | O(log n) |
| Call patient | extract-min | O(log n) |
| Merge departments | union | O(log n) |
| Make more urgent | decrease-key | O(log n) |
| Make less urgent | delete, then insert | O(log n) |
| Remove patient | delete | O(log n) |

The last three first have to find the patient, which is O(n) because a heap is only ordered by priority. The costs cover the heap operations only. Drawing the trees and saving the file visit every patient, so they are O(n).

## Files

| File | What it does |
|---|---|
| `src/BinomialHeap.h` | The binomial heap |
| `src/Hospital.*` | Departments, patients, triage order and saving |
| `src/Gui.*` | The screen, dialogs and merge steps |
| `src/main.cpp` | Window and Direct3D setup |
| `tests/tests.cpp` | Heap, hospital and saving tests |
