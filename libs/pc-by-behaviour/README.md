# The eight members of D3DX that Intel's compilers made: tested by behaviour, not proven by bytes

**What this is.** Everything else in `libs/pc` is judged by its bytes. These files cannot be. Eight members of `d3dx8.lib` (D3DX's mathematics for processors with SSE and SSE2) were made by two compilers of Intel, 4.5 and "Special Edition W2.0", as the objects say. Neither is at hand, and Microsoft's compiler gives other bytes. So these sources do what Microsoft's functions do, but they do not give their bytes. They stand apart from `libs/pc` for that reason: `libs/tools/judge_pc.py` does not see them, and its totals do not count them. In the program that equals the original byte for byte these eight members are Microsoft's.

**What "tested by behaviour" means here.** Microsoft's function, taken out of `d3dx8.lib`, and ours, compiled with the project's compiler, stand in one test program. Both are called with the same inputs at the same addresses, and afterwards every bit of the memory around must be equal, and so must what they return. That is no proof for all inputs: it says that among so many inputs, chosen to be hard, no difference was found.

## Files
| | |
|---|---|
| `D3DX8/<member>.cpp` | one file for each member, with its name |
| `D3DX8/d3dxmath_both.inl`, `d3dxquat_both.inl` | functions that the SSE and the SSE2 member both have, with the same instructions (compared); written once, included by both |
| `D3DX8/ssevec.h` | small helpers around the processor's instructions |
| `D3DX8/prototypes.inl` | the declarations |
| `tools/run.py`, `test.cpp`, `cases.h` | the test: how to build and run it, the program, the list of functions with their arguments |

## How to run the test
From the folder of the game's repository, with everything in place that the project's build needs:

    python3 -I libs/pc-by-behaviour/tools/run.py                      200,000 inputs for each function, about a minute and a half
    python3 -I libs/pc-by-behaviour/tools/run.py -n 1000000 -s 7      the run of the table below
    python3 -I libs/pc-by-behaviour/tools/run.py -v 3 <name>          one function or member, and up to 3 differences in full

Exit status 0 means that every bit was equal. Because of the two functions below, a run over everything ends with 1.

## The inputs
Usual numbers, numbers of all sizes, any 32 bits, angles at the borders of the quarters, and special ones: both zeros, both infinities, NaNs of several kinds, the smallest and the biggest numbers. Among the matrices: the identity, zeros, equal rows, whole numbers with a determinant of exactly 0, turns by 90 degrees, far too big and far too small ones. Also varied: how the arguments and the stack lie in memory, whether the result goes over an input, whether the optional pointer is NULL, and how exactly the x87 rounds.

## Results
56 functions, run with `-n 1000000 -s 7`. In 54 of them every bit was equal. In no function did a number, an infinity or a zero differ.

| Member | Function | Inputs | Result |
|---|---|---|---|
| `ssefasttable` | `sse_D3DXInitFastTable` | one table | 33 places filled, all with the right function |
| `ssefasttable2` | `sse2_D3DXInitFastTable` | one table | 34 places filled, all with the right function |
| `d3dxmathsse` | `sse_D3DXVec2Transform` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec2TransformCoord` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec2TransformNormal` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec4Normalize` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec2CatmullRom` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec3CatmullRom` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec4CatmullRom` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec2Hermite` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec3Hermite` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec4Hermite` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec2BaryCentric` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec3BaryCentric` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec4BaryCentric` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXPlaneIntersectLine` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec3TransformNormal` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec3Transform` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec3TransformCoord` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec4Transform` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXMatrixMultiply` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec3Normalize` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXPlaneNormalize` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXMatrixInverse` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXMatrixMultiplyTranspose` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXVec4Cross` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXMatrixDeterminant` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXPlaneFromPoints` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXMatrixShadow` | 1,000,000 | all equal, every bit |
| `d3dxmathsse` | `sse_D3DXMatrixReflect` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXVec3TransformNormal` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXVec3Transform` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXVec3TransformCoord` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXVec4Transform` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXMatrixMultiply` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXVec3Normalize` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXPlaneNormalize` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXMatrixInverse` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXMatrixMultiplyTranspose` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXVec4Cross` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXMatrixDeterminant` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXPlaneFromPoints` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXMatrixShadow` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXMatrixReflect` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXMatrixRotationX` | 1,000,000 | all equal, every bit |
| `d3dxmathsse2` | `sse2_D3DXMatrixRotationY` | 1,000,000 | all equal, every bit |
| `d3dxquatsse` | `sse_D3DXQuaternionMultiply` | 1,000,000 | all equal, every bit |
| `d3dxquatsse` | `sse_D3DXQuaternionNormalize` | 1,000,000 | all equal, every bit |
| `d3dxquatsse` | `sse_D3DXQuaternionInverse` | 1,000,000 | all equal, every bit |
| `d3dxquatsse` | `sse_D3DXQuaternionRotationMatrix` | 1,000,000 | **999,851 equal in every bit; 149 differ only in the bits of a NaN** (below) |
| `d3dxquatsse` | `sse_D3DXQuaternionRotationYawPitchRoll` | 1,000,000 | all equal, every bit |
| `d3dxquatsse2` | `sse2_D3DXQuaternionRotationMatrix` | 1,000,000 | **999,865 equal in every bit; 135 differ only in the bits of a NaN** (below) |
| `d3dxquatsse2` | `sse2_D3DXQuaternionRotationYawPitchRoll` | 1,000,000 | all equal, every bit |
| `d3dxtrigsse` | `sse_SinCos4` | 1,000,000 | all equal, every bit |
| `d3dxtrigsse2` | `sse2_SinCos4` | 1,000,000 | all equal, every bit |
| `d3dxtrigsse2` | `sse2_sincos` | 1,000,000 | all equal, every bit |

**The two that are not equal in every bit** are the two copies of `D3DXQuaternionRotationMatrix`, which the library too does on the x87 and not with SSE. When two different NaNs are added, one of them survives, and here it can be the other one: our compiler loads the two numbers of a sum in the other order, and none of nine other wordings changed that. The result is a NaN in both cases.

**How 75 becomes 56.** The judge's list has 75 entries for these members. 56 is the number of whole functions, by their names in the eight members. The judge counts the second entry of a function, behind its first lines, and two labels as entries of their own, and leaves out 8 functions of which the linker kept only the equal copy from the other member. All 75 entries lie in these 56 functions.

**Does the test see errors?** 22 were planted, one at a time. It saw 19, among them a changed last digit of a constant, another order of a sum and a wrong place in a table. The other three could not show: one was a constant that rounds to the same float, one gives the same result in every case, and one only turned round the factors of a product.

## Not checked
- A real processor of Intel or AMD. The test ran on a Mac, where Rosetta carries out the instructions. The estimates of `rcpps` and `rsqrtps` are the processor's own; both sides ask the same processor with the same numbers.
- The game with these functions in it.
- How fast they are.
- Other settings of the SSE unit than those with which a program starts.
- Functions of these members that the linker left out of the program (such as `sse2_atan2`). They are not written; each file names its own.

## Found on the way
`sse_D3DXVec2TransformCoord` has a mistake of its makers: it takes the wrong part of a calculation as 1 / w, which makes the result less exact (`BUG (original)` in `d3dxmathsse.cpp`). Our version repeats it. By name nothing calls the function, neither the game's source nor the D3DX sources in `libs/pc`.
