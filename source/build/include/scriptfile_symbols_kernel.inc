// Caller owns the packed records: NUL-terminated name followed by 32-bit value.
static char *scriptSymbolValueAddress(char *table, int32_t length, char const *name)
{
    if (!table) return nullptr;
    char *scanner = table;
    while (scanner - table < length)
    {
        if (!Bstrcasecmp(name, scanner))
            return scanner + strlen(scanner) + 1;
        scanner += strlen(scanner) + 1 + sizeof(int32_t);
    }
    return nullptr;
}
