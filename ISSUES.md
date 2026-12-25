# Known issues

- Time taken by HDMA is not charged to the CPU, and the memory refresh runs
  about 0.1 percent too slowly. Both differ slightly from a real console.
- Exact timing costs more CPU time. Slow devices can build with
  `-DLUFIA2_ENABLE_EXACT_TIMING=OFF`; loading then finishes early.
