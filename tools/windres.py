#!/usr/bin/env python3
import sys,os
# drop macro definitions containing <...>, which the preprocessor shell would treat as redirects
a=sys.argv[1:]; out=[]; i=0
while i<len(a):
    if a[i] in ('-D','/d') and i+1<len(a) and '<' in a[i+1]: i+=2; continue
    if a[i].startswith(('-D','/d')) and '<' in a[i]: i+=1; continue
    out.append(a[i]); i+=1
os.execvp('i686-w64-mingw32-windres',['i686-w64-mingw32-windres']+out)
