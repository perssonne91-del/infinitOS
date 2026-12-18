#include <windows.h>

int main(void) {
    static const char marker[] = "INFINITOS_WINE_EXEC_OK\n";
    DWORD written = 0;
    HANDLE file = CreateFileA("Z:\\tmp\\infinitos-wine-result.txt",
        GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 10;
    }
    if (!WriteFile(file, marker, sizeof(marker) - 1, &written, NULL) ||
        written != sizeof(marker) - 1) {
        CloseHandle(file);
        return 11;
    }
    CloseHandle(file);
    return 0;
}
