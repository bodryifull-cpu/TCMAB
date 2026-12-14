using System;
using System.IO;
using System.Linq;
using System.Text;

if (args.Length < 2)
{
    Console.WriteLine("usage: stringsx <file> <min-len> [filter]");
    return 1;
}

string path = args[0];
int minLen = int.Parse(args[1]);
string? filter = args.Length > 2 ? args[2] : null;

var filters = filter?.Split('|', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries) ?? Array.Empty<string>();

byte[] data = File.ReadAllBytes(path);

// ASCII strings
var ascii = new StringBuilder();
for (int i = 0; i < data.Length; i++)
{
    byte b = data[i];
    if (b is >= 0x20 and <= 0x7E or (byte)'\t')
    {
        ascii.Append((char)b);
    }
    else
    {
        Emit(i - ascii.Length, ascii.ToString());
        ascii.Clear();
    }
}
Emit(data.Length - ascii.Length, ascii.ToString());

// UTF-16LE strings
var utf16 = new StringBuilder();
int utf16Start = 0;
for (int i = 0; i + 1 < data.Length; i += 2)
{
    char c = (char)(data[i] | (data[i + 1] << 8));
    if (c is >= (char)0x20 and <= (char)0x7E or '\t')
    {
        if (utf16.Length == 0) utf16Start = i;
        utf16.Append(c);
    }
    else
    {
        EmitUtf16(utf16Start, utf16.ToString());
        utf16.Clear();
    }
}
EmitUtf16(data.Length - utf16.Length * 2, utf16.ToString());

void Emit(int offset, string s)
{
    if (s.Length < minLen) return;
    if (filters.Length > 0 && !filters.Any(f => s.IndexOf(f, StringComparison.OrdinalIgnoreCase) >= 0)) return;
    Console.WriteLine($"{offset:X8}\t{s}");
}

void EmitUtf16(int offset, string s)
{
    if (s.Length < minLen) return;
    if (filters.Length > 0 && !filters.Any(f => s.IndexOf(f, StringComparison.OrdinalIgnoreCase) >= 0)) return;
    Console.WriteLine($"{offset:X8}\tu:{s}");
}

return 0;
