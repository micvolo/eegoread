"""One application-owned macOS Keychain item; secrets never enter process arguments."""
import ctypes as C
import sys


class Keychain:
    def __init__(self, service="eegoread.books", account="session"):
        if sys.platform != "darwin":
            raise RuntimeError("Il login richiede il Portachiavi di macOS.")
        self.service, self.account = service.encode(), account.encode()
        self.sec = C.CDLL("/System/Library/Frameworks/Security.framework/Security")
        self.cf = C.CDLL("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation")
        self.cf.CFRelease.argtypes = [C.c_void_p]
        self.sec.SecKeychainFindGenericPassword.argtypes = [C.c_void_p, C.c_uint32, C.c_char_p,
            C.c_uint32, C.c_char_p, C.POINTER(C.c_uint32), C.POINTER(C.c_void_p), C.POINTER(C.c_void_p)]
        self.sec.SecKeychainAddGenericPassword.argtypes = [C.c_void_p, C.c_uint32, C.c_char_p,
            C.c_uint32, C.c_char_p, C.c_uint32, C.c_char_p, C.POINTER(C.c_void_p)]
        self.sec.SecKeychainItemModifyAttributesAndData.argtypes = [C.c_void_p, C.c_void_p, C.c_uint32, C.c_char_p]
        self.sec.SecKeychainItemFreeContent.argtypes = [C.c_void_p, C.c_void_p]
        self.sec.SecKeychainItemDelete.argtypes = [C.c_void_p]

    @staticmethod
    def check(status):
        if status:
            raise RuntimeError(f"Portachiavi macOS: errore {status}. Sbloccalo o autorizza Python e riprova.")

    def find(self, read=False):
        size, data, item = C.c_uint32(), C.c_void_p(), C.c_void_p()
        status = self.sec.SecKeychainFindGenericPassword(None, len(self.service), self.service,
            len(self.account), self.account, C.byref(size) if read else None,
            C.byref(data) if read else None, C.byref(item))
        if status == -25300:  # errSecItemNotFound
            return None, None
        self.check(status)
        try:
            value = C.string_at(data, size.value).decode() if read else None
        finally:
            if data:
                self.sec.SecKeychainItemFreeContent(None, data)
        return item, value

    def get(self):
        item, value = self.find(read=True)
        if item:
            self.cf.CFRelease(item)
        return value

    def put(self, value):
        data = value.encode()
        item, _ = self.find()
        if item:
            try:
                self.check(self.sec.SecKeychainItemModifyAttributesAndData(item, None, len(data), data))
            finally:
                self.cf.CFRelease(item)
        else:
            self.check(self.sec.SecKeychainAddGenericPassword(None, len(self.service), self.service,
                len(self.account), self.account, len(data), data, None))

    def delete(self):
        item, _ = self.find()
        if item:
            try:
                self.check(self.sec.SecKeychainItemDelete(item))
            finally:
                self.cf.CFRelease(item)
