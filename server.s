	.file	"server.c"
	.intel_syntax noprefix
	.text
	.type	send_all, @function
send_all:
.LFB6:
	.cfi_startproc
	endbr64
	push	rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	mov	rbp, rsp
	.cfi_def_cfa_register 6
	sub	rsp, 48
	mov	DWORD PTR -20[rbp], edi
	mov	QWORD PTR -32[rbp], rsi
	mov	QWORD PTR -40[rbp], rdx
	mov	QWORD PTR -16[rbp], 0
	jmp	.L2
.L7:
	mov	rax, QWORD PTR -40[rbp]
	sub	rax, QWORD PTR -16[rbp]
	mov	rdx, rax
	mov	rcx, QWORD PTR -32[rbp]
	mov	rax, QWORD PTR -16[rbp]
	lea	rsi, [rcx+rax]
	mov	eax, DWORD PTR -20[rbp]
	mov	ecx, 0
	mov	edi, eax
	call	send@PLT
	mov	QWORD PTR -8[rbp], rax
	cmp	QWORD PTR -8[rbp], 0
	jns	.L3
	call	__errno_location@PLT
	mov	eax, DWORD PTR [rax]
	cmp	eax, 4
	je	.L8
	mov	eax, -1
	jmp	.L6
.L3:
	mov	rax, QWORD PTR -8[rbp]
	add	QWORD PTR -16[rbp], rax
	jmp	.L2
.L8:
	nop
.L2:
	mov	rax, QWORD PTR -16[rbp]
	cmp	rax, QWORD PTR -40[rbp]
	jb	.L7
	mov	eax, 0
.L6:
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE6:
	.size	send_all, .-send_all
	.section	.rodata
.LC0:
	.string	"Server received: %.*s\n"
.LC1:
	.string	"send_all"
.LC2:
	.string	"Client disconnected."
.LC3:
	.string	"recv"
	.text
	.type	handle_client, @function
handle_client:
.LFB7:
	.cfi_startproc
	endbr64
	push	rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	mov	rbp, rsp
	.cfi_def_cfa_register 6
	sub	rsp, 1072
	mov	DWORD PTR -1060[rbp], edi
	mov	rax, QWORD PTR fs:40
	mov	QWORD PTR -8[rbp], rax
	xor	eax, eax
.L15:
	lea	rsi, -1040[rbp]
	mov	eax, DWORD PTR -1060[rbp]
	mov	ecx, 0
	mov	edx, 1024
	mov	edi, eax
	call	recv@PLT
	mov	QWORD PTR -1048[rbp], rax
	cmp	QWORD PTR -1048[rbp], 0
	jle	.L10
	mov	rax, QWORD PTR -1048[rbp]
	mov	esi, eax
	lea	rax, -1040[rbp]
	lea	rcx, .LC0[rip]
	mov	rdx, rax
	mov	rdi, rcx
	mov	eax, 0
	call	printf@PLT
	mov	rdx, QWORD PTR -1048[rbp]
	lea	rcx, -1040[rbp]
	mov	eax, DWORD PTR -1060[rbp]
	mov	rsi, rcx
	mov	edi, eax
	call	send_all
	test	eax, eax
	jns	.L15
	lea	rax, .LC1[rip]
	mov	rdi, rax
	call	perror@PLT
	jmp	.L12
.L10:
	cmp	QWORD PTR -1048[rbp], 0
	jne	.L13
	lea	rax, .LC2[rip]
	mov	rdi, rax
	call	puts@PLT
	jmp	.L12
.L13:
	call	__errno_location@PLT
	mov	eax, DWORD PTR [rax]
	cmp	eax, 4
	je	.L17
	lea	rax, .LC3[rip]
	mov	rdi, rax
	call	perror@PLT
	jmp	.L12
.L17:
	nop
	jmp	.L15
.L12:
	nop
	mov	rax, QWORD PTR -8[rbp]
	sub	rax, QWORD PTR fs:40
	je	.L16
	call	__stack_chk_fail@PLT
.L16:
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE7:
	.size	handle_client, .-handle_client
	.section	.rodata
.LC4:
	.string	"socket"
.LC5:
	.string	"setsockopt"
.LC6:
	.string	"bind"
.LC7:
	.string	"listen"
	.align 8
.LC8:
	.string	"Server is listening on port: %d\n"
.LC9:
	.string	"accept"
.LC10:
	.string	"inet_ntop"
.LC11:
	.string	"Client connected: %s:%d\n"
	.text
	.globl	main
	.type	main, @function
main:
.LFB8:
	.cfi_startproc
	endbr64
	push	rbp
	.cfi_def_cfa_offset 16
	.cfi_offset 6, -16
	mov	rbp, rsp
	.cfi_def_cfa_register 6
	sub	rsp, 80
	mov	rax, QWORD PTR fs:40
	mov	QWORD PTR -8[rbp], rax
	xor	eax, eax
	mov	DWORD PTR -80[rbp], 1
	mov	edx, 0
	mov	esi, 1
	mov	edi, 2
	call	socket@PLT
	mov	DWORD PTR -72[rbp], eax
	cmp	DWORD PTR -72[rbp], 0
	jns	.L19
	lea	rax, .LC4[rip]
	mov	rdi, rax
	call	perror@PLT
	mov	eax, 1
	jmp	.L30
.L19:
	lea	rdx, -80[rbp]
	mov	eax, DWORD PTR -72[rbp]
	mov	r8d, 4
	mov	rcx, rdx
	mov	edx, 2
	mov	esi, 1
	mov	edi, eax
	call	setsockopt@PLT
	test	eax, eax
	jns	.L21
	lea	rax, .LC5[rip]
	mov	rdi, rax
	call	perror@PLT
	mov	eax, DWORD PTR -72[rbp]
	mov	edi, eax
	call	close@PLT
	mov	eax, 1
	jmp	.L30
.L21:
	lea	rax, -64[rbp]
	mov	edx, 16
	mov	esi, 0
	mov	rdi, rax
	call	memset@PLT
	mov	WORD PTR -64[rbp], 2
	mov	edi, 0
	call	htonl@PLT
	mov	DWORD PTR -60[rbp], eax
	mov	edi, 9000
	call	htons@PLT
	mov	WORD PTR -62[rbp], ax
	lea	rcx, -64[rbp]
	mov	eax, DWORD PTR -72[rbp]
	mov	edx, 16
	mov	rsi, rcx
	mov	edi, eax
	call	bind@PLT
	test	eax, eax
	jns	.L22
	lea	rax, .LC6[rip]
	mov	rdi, rax
	call	perror@PLT
	mov	eax, DWORD PTR -72[rbp]
	mov	edi, eax
	call	close@PLT
	mov	eax, 1
	jmp	.L30
.L22:
	mov	eax, DWORD PTR -72[rbp]
	mov	esi, 16
	mov	edi, eax
	call	listen@PLT
	test	eax, eax
	jns	.L23
	lea	rax, .LC7[rip]
	mov	rdi, rax
	call	perror@PLT
	mov	eax, DWORD PTR -72[rbp]
	mov	edi, eax
	call	close@PLT
	mov	eax, 1
	jmp	.L30
.L23:
	lea	rax, .LC8[rip]
	mov	esi, 9000
	mov	rdi, rax
	mov	eax, 0
	call	printf@PLT
.L29:
	mov	DWORD PTR -76[rbp], 16
	lea	rdx, -76[rbp]
	lea	rcx, -48[rbp]
	mov	eax, DWORD PTR -72[rbp]
	mov	rsi, rcx
	mov	edi, eax
	call	accept@PLT
	mov	DWORD PTR -68[rbp], eax
	cmp	DWORD PTR -68[rbp], 0
	jns	.L24
	call	__errno_location@PLT
	mov	eax, DWORD PTR [rax]
	cmp	eax, 4
	je	.L32
	lea	rax, .LC9[rip]
	mov	rdi, rax
	call	perror@PLT
	jmp	.L28
.L24:
	lea	rax, -32[rbp]
	lea	rdx, -48[rbp]
	lea	rsi, 4[rdx]
	mov	ecx, 16
	mov	rdx, rax
	mov	edi, 2
	call	inet_ntop@PLT
	test	rax, rax
	jne	.L27
	lea	rax, .LC10[rip]
	mov	rdi, rax
	call	perror@PLT
	mov	eax, DWORD PTR -68[rbp]
	mov	edi, eax
	call	close@PLT
	jmp	.L28
.L27:
	movzx	eax, WORD PTR -46[rbp]
	movzx	eax, ax
	mov	edi, eax
	call	ntohs@PLT
	movzx	edx, ax
	lea	rax, -32[rbp]
	lea	rcx, .LC11[rip]
	mov	rsi, rax
	mov	rdi, rcx
	mov	eax, 0
	call	printf@PLT
	mov	eax, DWORD PTR -68[rbp]
	mov	edi, eax
	call	handle_client
	mov	eax, DWORD PTR -68[rbp]
	mov	edi, eax
	call	close@PLT
	jmp	.L29
.L32:
	nop
.L28:
	jmp	.L29
.L30:
	mov	rdx, QWORD PTR -8[rbp]
	sub	rdx, QWORD PTR fs:40
	je	.L31
	call	__stack_chk_fail@PLT
.L31:
	leave
	.cfi_def_cfa 7, 8
	ret
	.cfi_endproc
.LFE8:
	.size	main, .-main
	.ident	"GCC: (Ubuntu 15.2.0-16ubuntu1) 15.2.0"
	.section	.note.GNU-stack,"",@progbits
	.section	.note.gnu.property,"a"
	.align 8
	.long	1f - 0f
	.long	4f - 1f
	.long	5
0:
	.string	"GNU"
1:
	.align 8
	.long	0xc0000002
	.long	3f - 2f
2:
	.long	0x3
3:
	.align 8
4:
