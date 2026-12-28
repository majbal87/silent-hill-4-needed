; __tls_array: where a thread finds the list of its own variables. No variable but a number: the compiler reads fs:[__tls_array] when a source has __declspec(thread). In the runtime of Visual C++ a file of this name
; (atlssup.asm) gives it as 2ch; the Xbox's program reads fs:[4].
        .586p
        public  __tls_array
__tls_array equ 4
        end
