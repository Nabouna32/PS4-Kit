// SPDX-License-Identifier: MIT
using System;
using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;

public static class KitWitness
{
    [StructLayout(LayoutKind.Sequential)]
    struct Buffer { public uint Size; public IntPtr Data; }
    [StructLayout(LayoutKind.Sequential)]
    struct Message {
        public IntPtr Name;
        public int Length;
        public IntPtr Buffers;
        public uint Count;
        public Buffer Control;
        public uint Flags;
    }
    [UnmanagedFunctionPointer(CallingConvention.StdCall, SetLastError=true)]
    delegate int Receive(IntPtr fd, ref Message message, out uint size, IntPtr overlapped, IntPtr callback);

    static byte[] Packet(int phase, bool reply)
    {
        return System.Text.Encoding.ASCII.GetBytes(
            "\0\0\0\0\0\u0001\0\0\0\0\0\0\u0007kit9" + (reply ? "r" : "q") +
            "0" + phase + "\u0007invalid\0\0\u0001\0\u0001");
    }

    static Socket TestClient(IPAddress local)
    {
        var client = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
        client.Bind(new IPEndPoint(local, 0));
        client.Ttl = 255;
        client.ReceiveTimeout = 1000;
        return client;
    }

    static void CheckReply(Socket client, int phase)
    {
        byte[] response = new byte[34];
        if (client.Receive(response) != 33 || !response.AsSpan(0,33).SequenceEqual(Packet(phase,true)))
            throw new InvalidOperationException("Réponse sur port automatique incorrecte");
    }

    public static void Run(string address, string console, bool test)
    {
        if (!Environment.Is64BitProcess) throw new PlatformNotSupportedException();
        var local = IPAddress.Parse(address);
        var source = IPAddress.Parse(console);
        if (!test && local.Equals(source)) throw new ArgumentException();
        using var s = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
        s.SetSocketOption(SocketOptionLevel.Socket, SocketOptionName.ReuseAddress, true);
        s.Bind(new IPEndPoint(test ? local : IPAddress.Any, test ? 0 : 55353));
        using var first = test ? TestClient(local) : null;
        using var second = test ? TestClient(local) : null;
        var target = test ? (IPEndPoint)s.LocalEndPoint : new IPEndPoint(IPAddress.Parse("224.0.0.251"), 55353);
        if (!test) {
            s.SetSocketOption(SocketOptionLevel.IP, SocketOptionName.AddMembership,
                              new MulticastOption(target.Address, local));
            s.SetSocketOption(SocketOptionLevel.IP, SocketOptionName.MulticastInterface, local.GetAddressBytes());
            s.MulticastLoopback = false;
        }
        s.SetSocketOption(SocketOptionLevel.IP, test ? SocketOptionName.IpTimeToLive :
                          SocketOptionName.MulticastTimeToLive, 255);
        // IP_RECVTTL et WSAID_WSARECVMSG sous Winsock 64 bits.
        s.SetSocketOption(SocketOptionLevel.IP, (SocketOptionName)21, 1);
        byte[] ptr = new byte[8];
        s.IOControl(unchecked((int)0xc8000006), new Guid("f689d7c8-6f1f-436b-8a53-e54fe351c322").ToByteArray(), ptr);
        var receive = Marshal.GetDelegateForFunctionPointer<Receive>((IntPtr)BitConverter.ToInt64(ptr));
        IntPtr memory = Marshal.AllocHGlobal(4096);
        try {
            var data = new Buffer {Size=3840, Data=memory+256};
            Marshal.StructureToPtr(data, memory, false);
            Console.WriteLine("A09 READY");
            var timer = System.Diagnostics.Stopwatch.StartNew();
            int mask = 0;
            if (test) {
                first.SendTo(Packet(1,false),target);
                second.SendTo(Packet(2,false),target);
            }
            while (timer.Elapsed.TotalSeconds < (test ? 3 : 180) && mask != 3) {
                if (!s.Poll(250000, SelectMode.SelectRead)) continue;
                var msg = new Message {Name=memory+16, Length=16, Buffers=memory, Count=1,
                                       Control=new Buffer {Size=192, Data=memory+48}};
                if (receive(s.Handle, ref msg, out uint size, IntPtr.Zero, IntPtr.Zero) != 0) {
                    int error = Marshal.GetLastWin32Error();
                    if (error == 10040) continue;
                    throw new SocketException(error);
                }
                int port = (ushort)IPAddress.NetworkToHostOrder(Marshal.ReadInt16(msg.Name,2));
                if (size != 33 || msg.Length != 16 ||
                    Marshal.ReadInt32(msg.Name,4) != BitConverter.ToInt32(source.GetAddressBytes()) ||
                    port == 0) continue;
                byte[] packet = new byte[size];
                Marshal.Copy(data.Data, packet, 0, packet.Length);
                int phase = packet[19]-48;
                if ((phase != 1 && phase != 2) || !packet.AsSpan().SequenceEqual(Packet(phase,false))) continue;
                IntPtr c = msg.Control.Data;
                if (msg.Control.Size < 20 || Marshal.ReadInt64(c) < 20 ||
                    Marshal.ReadInt32(c,8) != 0 || Marshal.ReadInt32(c,12) != 4)
                    throw new InvalidOperationException("TTL absent");
                int ttl = Marshal.ReadInt32(c,16);
                Console.WriteLine($"A09 phase={phase} TTL={ttl} port={port}");
                if (ttl != 255) throw new InvalidOperationException("TTL incorrect");
                if (s.SendTo(Packet(phase,true), new IPEndPoint(target.Address, port)) != size) throw new InvalidOperationException();
                mask |= 1 << (phase-1);
            }
            if (mask != 3) throw new TimeoutException("Échange incomplet");
            if (test) {
                CheckReply(first, 1);
                CheckReply(second, 2);
            }
            Console.WriteLine(test ? "A09 SELFTEST PASS" : "A09 WITNESS PASS");
        } finally { Marshal.FreeHGlobal(memory); }
    }
}
