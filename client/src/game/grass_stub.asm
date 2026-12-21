; The function that finds the ground under a tuft of grass leaves rdx, r8 and r9 as they are, and the game's compiler
; counts on it in every caller. Ours, written in C++, does not: this stands between them.
extern sampde_grass_ground:proc

.code

sampde_grass_ground_stub proc frame
    push rdx
    .allocstack 8
    push r8
    .allocstack 8
    push r9
    .allocstack 8
    sub rsp, 20h
    .allocstack 20h
    .endprolog
    call sampde_grass_ground
    add rsp, 20h
    pop r9
    pop r8
    pop rdx
    ret
sampde_grass_ground_stub endp

end
