using System;
using System.Buffers.Binary;
using System.IO;
using System.Net.Http;
using System.Reflection.PortableExecutable;
using System.Text;

const string SymbolServer = "https://msdl.microsoft.com/download/symbols";

if (args.Length < 1)
{
    Console.WriteLine("usage: checkpdb <pe-file>");
    return 1;
}

string path = args[0];
using var fs = File.OpenRead(path);
using var pe = new PEReader(fs);

bool any = false;
foreach (var entry in pe.ReadDebugDirectory())
{
    if (entry.Type != DebugDirectoryEntryType.CodeView)
        continue;

    fs.Position = entry.DataPointer;
    byte[] bytes = new byte[entry.DataSize];
    int read = fs.Read(bytes, 0, bytes.Length);
    if (read < 24 + 1 || bytes[0] != (byte)'R' || bytes[1] != (byte)'S' || bytes[2] != (byte)'D' || bytes[3] != (byte)'S')
        continue;

    var guid = new Guid(bytes[4..20]);
    int age = BinaryPrimitives.ReadInt32LittleEndian(bytes.AsSpan(20));
    int nul = Array.IndexOf(bytes, (byte)0, 24);
    string pdbName = Encoding.ASCII.GetString(bytes, 24, (nul < 0 ? bytes.Length : nul) - 24);

    any = true;
    Console.WriteLine($"PDB: {pdbName}");
    Console.WriteLine($"GUID: {guid}");
    Console.WriteLine($"Age: {age}");

    string encoded = pdbName.Replace('\\', '/');
    string url = $"{SymbolServer}/{encoded}/{guid}{age}/{encoded}";
    Console.WriteLine($"URL: {url}");

    try
    {
        using var client = new HttpClient { Timeout = TimeSpan.FromSeconds(30) };
        var resp = client.Send(new HttpRequestMessage(HttpMethod.Head, url));
        int status = (int)resp.StatusCode;
        Console.WriteLine(status == 200 ? "STATUS: 200 OK (PDB available)" : $"STATUS: {status} (unexpected)");
    }
    catch (HttpRequestException ex)
    {
        Console.WriteLine($"ERROR: {ex.Message}");
    }
}

if (!any)
{
    Console.WriteLine("[checkpdb] no RSDS CodeView debug directory found");
    return 1;
}

return 0;
