target remote 127.0.0.1:PORT
break count.asm:11
continue
info registers pc a0
continue
info registers a0
stepi
info registers a0
kill
