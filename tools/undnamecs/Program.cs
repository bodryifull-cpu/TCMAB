using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

const uint UNDNAME_COMPLETE = 0x0000;

[DllImport("dbghelp.dll", CharSet = CharSet.Ansi, CallingConvention = CallingConvention.Winapi)]
static extern bool UnDecorateSymbolName(string DecoratedName, StringBuilder UnDecoratedName, int UndecoratedLength, uint Flags);

if (args.Length < 1)
{
    Console.WriteLine("usage: undnamecs <file-with-decorated-names>");
    return 1;
}

foreach (var line in File.ReadLines(args[0]))
{
    var name = line.Trim();
    if (string.IsNullOrEmpty(name) || name[0] != '?')
        continue;

    var sb = new StringBuilder(4096);
    if (UnDecorateSymbolName(name, sb, sb.Capacity, UNDNAME_COMPLETE))
    {
        Console.WriteLine(sb.ToString());
    }
    else
    {
        Console.WriteLine($"# FAILED: {name}");
    }
}

return 0;
