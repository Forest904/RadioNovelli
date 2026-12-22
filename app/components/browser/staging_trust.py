"""Import the provisioned staging certificate into the browser's RAM-only HOME."""
def install_staging_cert(der):
    import ctypes as c
    from pathlib import Path

    class Item(c.Structure):
        _fields_ = [("kind", c.c_uint), ("data", c.c_char_p), ("size", c.c_uint)]

    class Trust(c.Structure):
        _fields_ = [("ssl", c.c_uint), ("email", c.c_uint), ("objects", c.c_uint)]

    lib = c.CDLL("libnss3.so")

    def function(name, result, *arguments):
        fn = getattr(lib, name)
        fn.restype, fn.argtypes = result, arguments
        return fn

    def require(ok):
        if not ok:
            raise RuntimeError("Archivio CA di staging non disponibile")

    db = Path.home() / ".pki/nssdb"
    db.mkdir(mode=0o700, parents=True, exist_ok=True)
    ptr = c.c_void_p
    require(function("NSS_InitReadWrite", c.c_int, c.c_char_p)(
        ("sql:" + str(db)).encode()) == 0)
    slot = cert = None
    try:
        slot = function("PK11_GetInternalKeySlot", ptr)()
        require(slot)
        if function("PK11_NeedUserInit", c.c_int, ptr)(slot):
            require(function("PK11_InitPin", c.c_int, ptr, c.c_char_p, c.c_char_p)(
                slot, None, b"") == 0)
        handle = function("CERT_GetDefaultCertDB", ptr)()
        item = Item(0, der, len(der))
        cert = function("CERT_NewTempCertificate", ptr, ptr, c.POINTER(Item),
                        c.c_char_p, c.c_int, c.c_int)(handle, c.byref(item), None, 0, 1)
        require(cert)
        # CERTDB_VALID_CA | CERTDB_TRUSTED_CA, TLS only.
        require(function("__CERT_AddTempCertToPerm", c.c_int, ptr, c.c_char_p,
                         c.POINTER(Trust))(cert, b"Radio staging", c.byref(Trust(24, 0, 0))) == 0)
    finally:
        if cert:
            function("CERT_DestroyCertificate", None, ptr)(cert)
        if slot:
            function("PK11_FreeSlot", None, ptr)(slot)
        require(function("NSS_Shutdown", c.c_int)() == 0)
