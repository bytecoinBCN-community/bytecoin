import sys, zipfile, os
src, dst, top = sys.argv[1], sys.argv[2], sys.argv[3]
with zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for n in sorted(os.listdir(src)):
        zi = zipfile.ZipInfo(top + '/' + n, (2026, 12, 1, 0, 0, 0))
        zi.compress_type = zipfile.ZIP_DEFLATED
        zi.external_attr = 0o100644 << 16
        zi.create_system = 3
        with open(os.path.join(src, n), 'rb') as f:
            z.writestr(zi, f.read(), compresslevel=9)
