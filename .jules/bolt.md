## 2026-03-29 - Avoid thread_local C++ Random Distributions in Hot Loops
**Learning:** Marking random distributions as `static thread_local` inside high-frequency member functions adds TLS lookup overhead (`__tls_get_addr`) on Linux GCC, which is slower than constructing lightweight distributions on the stack.
**Action:** Keep stack-allocated distribution objects or pass state explicitly in hot loops instead of relying on `thread_local`.
