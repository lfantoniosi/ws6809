* Native leaf equivalents of ws_navigation.c's reference line counters.
* CMOC arguments: navigation pointer, begin offset, exclusive end offset.
* Count CR/LF at its LF, standalone CR at its CR; preserve Y and U.
        section code
        export _ws_nav_count_lines
        export _ws_nav_edit_line_count
_ws_nav_edit_line_count
        ldx 2,s
        ldd 6,s
        cmpd 2,x
        bhs edit_end
        addd #1
        std 6,s
edit_end
        ldd 4,s
        beq _ws_nav_count_lines
        subd #1
        std 4,s
_ws_nav_count_lines
        pshs y,u
        ldu 6,s
        ldx ,u
        ldd 2,u
        leay d,x
        pshs y
        ldd 12,s
        leay d,x
        pshs y
        ldd 12,s
        leax d,x
        ldu #0
count_next
        cmpx ,s
        bhs count_done
        lda ,x+
        anda #$7f
        cmpa #10
        beq count_add
        cmpa #13
        bne count_next
        cmpx 2,s
        beq count_add
        lda ,x
        anda #$7f
        cmpa #10
        beq count_next
count_add
        leau 1,u
        bra count_next
count_done
        tfr u,d
        leas 4,s
        puls y,u,pc
        endsection
