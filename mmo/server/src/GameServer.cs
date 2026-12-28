using System;
using System.Buffers;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Threading;
using System.Threading.Tasks;
using Google.Protobuf;
using PortfolioMmo.Contract;

namespace PortfolioMmo.Server
{
    /// <summary>
    /// 연결을 받고 20Hz 틱 루프를 돌린다. 틱마다 받은 패킷을 월드에 넘기고, 월드를 한 틱 진행하고,
    /// 연결마다 이번 틱의 패킷을 한 버퍼로 보낸다. 월드는 이 루프에서만 고친다.
    /// </summary>
    public sealed class GameServer
    {
        /// <summary>
        /// 로그인하지 않고 버틸 수 있는 틱 수(10초).
        /// </summary>
        private const uint LoginTimeoutTicks = 10 * Units.TicksPerSecond;

        /// <summary>
        /// 아무것도 받지 못하고 버틸 수 있는 틱 수의 기본값. 클라이언트는 그보다 짧은 간격으로 Ping을 보낸다.
        /// </summary>
        private const uint IdleTimeoutTicks = (uint)Constant.IdleTimeoutSeconds * Units.TicksPerSecond;

        /// <summary>
        /// 통계를 찍는 간격(틱, 10초).
        /// </summary>
        private const uint StatsIntervalTicks = 10 * Units.TicksPerSecond;

        /// <summary>
        /// 내려갈 때 클라이언트가 연결을 닫기를 기다리는 시간.
        /// </summary>
        private static readonly TimeSpan s_shutdownTimeout = TimeSpan.FromSeconds(5);

        /// <summary>
        /// 연결을 받는 소켓.
        /// </summary>
        private readonly TcpListener _listener;

        /// <summary>
        /// 월드. 틱 루프에서만 부른다.
        /// </summary>
        private readonly World _world;

        /// <summary>
        /// 아무것도 받지 못하고 버틸 수 있는 틱 수. 넘으면 IDLE_TIMEOUT으로 끊는다.
        /// </summary>
        private readonly uint _idleTimeoutTicks;

        /// <summary>
        /// 소켓 쪽에서 틱 루프로 넘기는 일.
        /// </summary>
        private readonly ConcurrentQueue<Inbound> _inbound = new ConcurrentQueue<Inbound>();

        /// <summary>
        /// 열려 있는 연결. 틱 루프에서만 고친다.
        /// </summary>
        private readonly List<Connection> _connections = new List<Connection>();

        /// <summary>
        /// 통계 로그의 차례(10초마다).
        /// </summary>
        private readonly Periodic _statsReport = new Periodic(StatsIntervalTicks, StatsIntervalTicks);

        /// <summary>
        /// 이번 통계 구간의 틱 수.
        /// </summary>
        private int _statsTicks;

        /// <summary>
        /// 이번 통계 구간에서 틱을 처리한 시간의 합.
        /// </summary>
        private TimeSpan _statsTickTime;

        /// <summary>
        /// 이번 통계 구간에서 가장 오래 걸린 틱.
        /// </summary>
        private TimeSpan _statsMaxTickTime;

        /// <summary>
        /// 가장 오래 걸린 틱 안에서 GC가 스레드를 멈춘 시간(53).
        /// </summary>
        private TimeSpan _statsMaxTickPause;

        /// <summary>
        /// 이번 통계 구간이 시작될 때까지 GC가 멈춘 시간의 합.
        /// </summary>
        private TimeSpan _statsPauseStarted = GC.GetTotalPauseDuration();

        /// <summary>
        /// 이번 통계 구간에 보낸 바이트(TCP/IP 머리 제외).
        /// </summary>
        private long _statsSentBytes;

        /// <summary>
        /// 이번 통계 구간이 시작된 때.
        /// </summary>
        private long _statsStarted = Stopwatch.GetTimestamp();

        /// <summary>
        /// 이번 통계 구간이 시작될 때 프로세스가 쓴 CPU 시간.
        /// </summary>
        private TimeSpan _statsCpuStarted = Environment.CpuUsage.TotalTime;

        /// <summary>
        /// 이번 통계 구간이 시작될 때까지 할당한 바이트.
        /// </summary>
        private long _statsAllocatedStarted = GC.GetTotalAllocatedBytes();

        /// <summary>
        /// 차례별 시간, 패킷 종류별 수와 바이트, 보내기 큐, 타이머의 흔들림.
        /// </summary>
        private readonly TickProfile _profile = new TickProfile(Stopwatch.Frequency);

        /// <summary>
        /// 이번 틱에 지난 틱 수를 실제 시간으로 구한다(79. 틱이 밀려도 게임 시간이 실제 시간을 따라감).
        /// </summary>
        private readonly TickClock _clock = new TickClock(Stopwatch.Frequency);
        private readonly EntityMovesEncoder _moves = new EntityMovesEncoder();

        /// <summary>
        /// 한 연결의 틱 패킷을 이어 쓰는 곳. 연결마다 비워서 다시 쓰고, 다 쓴 바이트를 풀에서 빌린 버퍼에 옮긴다(53).
        /// </summary>
        private readonly MemoryStream _frameStream = new MemoryStream();
        private readonly CodedOutputStream _frameOutput;

        /// <summary>
        /// endpoint에서 연결을 받을 서버를 만든다. 포트가 0이면 RunAsync를 부른 뒤 Port에서 실제 포트를 읽는다.
        /// idleTimeoutTicks는 테스트가 짧게 줄 때만 넘긴다.
        /// </summary>
        public GameServer(IPEndPoint endpoint, World world, uint idleTimeoutTicks = IdleTimeoutTicks)
        {
            _listener = new TcpListener(endpoint);
            _world = world;
            _idleTimeoutTicks = idleTimeoutTicks;
            _frameOutput = new CodedOutputStream(_frameStream, leaveOpen: true);
        }

        /// <summary>
        /// 연결을 받는 포트.
        /// </summary>
        public int Port => ((IPEndPoint)_listener.LocalEndpoint).Port;

        /// <summary>
        /// cancellationToken이 취소될 때까지 서버를 돌린다. 취소되면 모두에게 SERVER_SHUTDOWN을 보내고(빠지는 플레이어마다 사본을 넣음), 저장 스레드의 큐를
        /// 한도(10초) 안에서 다 쓴 뒤 닫고 0을, 다 쓰지 못했으면 1을 낸다. 입력 밖의 차례에서 예외가 나거나 저장 스레드의 쓰기가 실패하면 틱을 멈추고 새 사본 없이 이미 큐에 든 묶음만
        /// 같은 한도 안에서 마저 쓴 뒤 1을 낸다(39. systemd가 다시 띄움).
        /// </summary>
        public async Task<int> RunAsync(CancellationToken cancellationToken)
        {
            _listener.Start();
            // 오류로 멈출 때도 받기를 먼저 그치게 연결한 토큰으로 받는다(멈춘 소켓에서 받으면 던짐).
            using var stopping = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
            Task accepting = AcceptAsync(stopping.Token);
            using var timer = new PeriodicTimer(TimeSpan.FromSeconds(1.0 / Units.TicksPerSecond));
            bool failed = false;
            try
            {
                while (!failed && await timer.WaitForNextTickAsync(cancellationToken))
                {
                    failed = !RunTickSafely();
                }
            }
            catch (OperationCanceledException)
            {
                // 내려간다.
            }

            stopping.Cancel();
            _listener.Stop();
            await accepting;
            if (failed)
            {
                _world.WaitForSaves(World.ShutdownSaveLimit);
                foreach (Connection connection in _connections)
                {
                    connection.Abort();
                }

                return 1;
            }

            // 내려갈 때는 틱을 진행하지 않으므로 지금 번호로 받는다.
            Drain(_world.Tick);
            foreach (Connection connection in _connections)
            {
                _world.Kick(connection.Session, KickReason.ServerShutdown);
            }

            bool saved = _world.SaveAll() && !_world.SaveFailed;

            Task[] closed = _connections.Select(connection => connection.Closed).ToArray();
            Flush();
            try
            {
                await Task.WhenAll(closed).WaitAsync(s_shutdownTimeout);
            }
            catch (TimeoutException)
            {
                // 닫지 않는 클라이언트는 더 기다리지 않는다.
            }

            return saved ? 0 : 1;
        }

        /// <summary>
        /// 틱 하나를 돌린다. 입력의 예외는 월드가 그 연결만 끊어 여기까지 오지 않는다. 그 밖의 차례에서 예외가 났거나 저장 스레드의 쓰기가 실패했으면 false다.
        /// </summary>
        private bool RunTickSafely()
        {
            try
            {
                RunTick();
            }
            catch (Exception exception)
            {
                Console.Error.WriteLine($"Tick {_world.Tick} failed; stopping: {exception}");
                return false;
            }

            if (_world.SaveFailed)
            {
                Console.Error.WriteLine("A save batch failed to write; stopping without new snapshots.");
                return false;
            }

            return true;
        }

        /// <summary>
        /// 이번 틱의 패킷을 한 버퍼에 이어 쓴다(길이 구분 프레임). 버퍼는 ArrayPool&lt;byte&gt;.Shared에서 빌리고 Connection이 돌려준다(53).
        /// 패킷마다 종류와 바이트를 측정에 넘긴다. EntityMoves는 원소를 틱에 한 번만 인코딩해 연결마다 이어 붙인다(51. 보는 연결 수만큼 다시 인코딩하지 않음).
        /// </summary>
        private ArraySegment<byte> Serialize(List<Packet> packets)
        {
            _frameStream.SetLength(0);
            int expected = 0;
            foreach (Packet packet in packets)
            {
                bool moves = packet.BodyCase == Packet.BodyOneofCase.EntityMoves;
                int packetSize = moves ? _moves.PacketSize(packet.EntityMoves) : packet.CalculateSize();

                // 보내지 못하고 끊는 연결의 것도 센다(드묾). 그래서 종류별 합이 송신량보다 조금 클 수 있다.
                int framed = CodedOutputStream.ComputeLengthSize(packetSize) + packetSize;
                expected += framed;
                _profile.Sent(packet.BodyCase, framed);
                _frameOutput.WriteLength(packetSize);
                if (moves)
                {
                    _moves.WritePacket(_frameOutput, packet.EntityMoves);
                }
                else
                {
                    packet.WriteTo(_frameOutput);
                }
            }

            _frameOutput.Flush();
            int size = (int)_frameStream.Length;

            // 앞에 쓴 길이가 실제로 쓴 바이트와 어긋나면(EntityMovesEncoder의 버그) 프레임이 깨지므로 보내지 않는다.
            if (size != expected)
            {
                throw new InvalidOperationException($"Frame has {size} bytes but its packets declared {expected}.");
            }

            byte[] frame = ArrayPool<byte>.Shared.Rent(size);
            _frameStream.GetBuffer().AsSpan(0, size).CopyTo(frame);
            return new ArraySegment<byte>(frame, 0, size);
        }

        /// <summary>
        /// 연결을 받아 큐에 알리고 받기·보내기를 시작한다.
        /// </summary>
        private async Task AcceptAsync(CancellationToken cancellationToken)
        {
            while (!cancellationToken.IsCancellationRequested)
            {
                Socket? socket = null;
                Connection connection;
                try
                {
                    socket = await _listener.AcceptSocketAsync(cancellationToken);
                    connection = new Connection(socket);
                }
                catch (OperationCanceledException)
                {
                    return;
                }
                catch (SocketException exception)
                {
                    // 파일 핸들이 모자라거나 받자마자 끊긴 소켓 때문에 받기를 멈추지 않는다.
                    socket?.Dispose();
                    Console.Error.WriteLine($"Accept failed: {exception.SocketErrorCode}");
                    await Task.Delay(100, CancellationToken.None);
                    continue;
                }

                _inbound.Enqueue(new Inbound(connection, InboundKind.Connected));
                connection.Start(_inbound);
            }
        }

        /// <summary>
        /// 틱 하나: 받은 일 처리 → 월드 진행 → 보내기.
        /// </summary>
        private void RunTick()
        {
            long started = Stopwatch.GetTimestamp();
            TimeSpan pauseStarted = GC.GetTotalPauseDuration();
            _profile.TickStarted(started);
            // 밀린 틱을 몰아서 돌리지 않고, 지난 틱 수만큼 한 번에 진행한다(100 ms가 걸린 틱 다음은 번호가 2 오름).
            uint elapsedTicks = _clock.Advance(started);
            // 받은 때는 이번 틱을 진행한 뒤의 번호로 남긴다. 루프가 늦게 돈 동안 온 패킷을 건너뛴 틱만큼 오래된 것으로 보아 끊지 않게 한다.
            Drain(_world.Tick + elapsedTicks);
            long drained = Stopwatch.GetTimestamp();
            _profile.Add(TickPhase.Input, drained - started);
            _world.Step(elapsedTicks, _profile);
            long stepped = Stopwatch.GetTimestamp();
            _statsSentBytes += Flush();
            long flushed = Stopwatch.GetTimestamp();
            _profile.Add(TickPhase.Send, flushed - stepped);

            TimeSpan elapsed = Stopwatch.GetElapsedTime(started, flushed);
            _statsTicks++;
            _statsTickTime += elapsed;
            if (elapsed > _statsMaxTickTime)
            {
                _statsMaxTickTime = elapsed;
                _statsMaxTickPause = GC.GetTotalPauseDuration() - pauseStarted;
            }

            // 50 ms를 넘은 틱은 10초를 기다리지 않고 그 틱의 차례별 시간과 함께 바로 남긴다.
            if (_profile.TickEnded(_world.Tick, flushed - started) is string slow)
            {
                Console.WriteLine(slow);
            }

            if (_statsReport.Due(_world.Tick))
            {
                ReportStats();
            }
        }

        /// <summary>
        /// 소켓 쪽에서 넘어온 일을 들어온 순서대로 월드에 넘긴다. tick은 연결과 받은 때로 남길 번호다(이번 틱을 진행한 뒤의 번호).
        /// </summary>
        private void Drain(uint tick)
        {
            // 시작할 때 있던 것까지만 꺼낸다. 꺼내는 동안 계속 들어와도 틱이 끝난다.
            for (int left = _inbound.Count; (left > 0) && _inbound.TryDequeue(out Inbound item); left--)
            {
                Session session = item.Connection.Session;
                switch (item.Kind)
                {
                    case InboundKind.Connected:
                        session.ConnectedTick = tick;
                        session.LastReceivedTick = tick;
                        _connections.Add(item.Connection);
                        break;
                    case InboundKind.Received:
                        item.Connection.Handled();
                        session.LastReceivedTick = tick;
                        _world.Receive(session, item.Packet!);
                        break;
                    case InboundKind.Flooded:
                        _world.Kick(session, KickReason.RateLimited);
                        break;
                    case InboundKind.Malformed:
                        _world.Kick(session, KickReason.MalformedPacket);
                        break;
                    case InboundKind.Disconnected:
                        _world.Disconnect(session);
                        break;
                }
            }
        }

        /// <summary>
        /// 연결마다 이번 틱의 패킷을 한 버퍼로 보내고, 끊기로 한 연결을 닫는다. 보낸 바이트 수를 돌려준다.
        /// </summary>
        private int Flush()
        {
            int sent = 0;
            for (int index = _connections.Count - 1; index >= 0; index--)
            {
                Connection connection = _connections[index];
                Session session = connection.Session;
                if ((session.LoginId == null) && !session.IsClosing && (_world.Tick - session.ConnectedTick > LoginTimeoutTicks))
                {
                    session.Close();
                }

                // 연결이 끊긴 것을 TCP가 알려 주지 않는 경우(망이 바뀐 휴대폰, 멈춘 앱)에 개체가 월드에 남지 않게 한다.
                if (!session.IsClosing && (_world.Tick - session.LastReceivedTick > _idleTimeoutTicks))
                {
                    _world.Kick(session, KickReason.IdleTimeout);
                }

                if (session.Outbox.Count > 0)
                {
                    ArraySegment<byte> frame = Serialize(session.Outbox);
                    _world.Recycle(session.Outbox);
                    session.Outbox.Clear();
                    if (connection.TrySend(frame))
                    {
                        sent += frame.Count;
                        _profile.Queued(connection.QueuedFrames);
                    }
                    else
                    {
                        // 클라이언트가 2초 넘게 따라오지 못한다. 쌓인 것을 버리고 끊는다.
                        _world.Disconnect(session);
                        connection.Abort();
                    }
                }

                if (session.IsClosing)
                {
                    connection.Close();
                    _connections[index] = _connections[^1];
                    _connections.RemoveAt(_connections.Count - 1);
                }
            }

            // 이 틱의 EntityMove 객체는 다음 틱에 새로 만들어지므로 그 바이트를 버린다.
            _moves.Clear();
            return sent;
        }

        /// <summary>
        /// 지난 통계 구간의 틱 시간, 송신량, CPU, 메모리와 그 아래 줄들에 차례별 시간, 타이머, 패킷 종류를 찍고 구간을 다시 시작한다.
        /// </summary>
        private void ReportStats()
        {
            double seconds = Stopwatch.GetElapsedTime(_statsStarted).TotalSeconds;
            TimeSpan cpu = Environment.CpuUsage.TotalTime;
            long allocated = GC.GetTotalAllocatedBytes();
            TimeSpan paused = GC.GetTotalPauseDuration();
            int players = _world.PlayerCount;
            double sentPerSecond = _statsSentBytes / seconds;
            Console.WriteLine(
                $"tick {_world.Tick}: players {players}, visible {_world.AverageVisible:F1}, "
                + $"tick avg {_statsTickTime.TotalMilliseconds / _statsTicks:F2} ms max {_statsMaxTickTime.TotalMilliseconds:F2} ms, "
                + $"sent {sentPerSecond / 1e6:F2} MB/s ({(players == 0 ? 0 : sentPerSecond / players):F0} B/s per player), "
                + $"cpu {(cpu - _statsCpuStarted).TotalSeconds / seconds * 100:F0}%, "
                + $"heap {GC.GetTotalMemory(false) / 1e6:F0} MB, working set {Environment.WorkingSet / 1e6:F0} MB, "
                + $"alloc {(allocated - _statsAllocatedStarted) / seconds / 1e6:F1} MB/s, "
                + $"gc {GC.CollectionCount(0)}/{GC.CollectionCount(1)}/{GC.CollectionCount(2)} "
                + $"pause {(paused - _statsPauseStarted).TotalMilliseconds:F1} ms (max tick {_statsMaxTickPause.TotalMilliseconds:F2} ms)\n{_world.SaveReport()}\n{_profile.Report()}");

            _statsTicks = 0;
            _statsTickTime = TimeSpan.Zero;
            _statsMaxTickTime = TimeSpan.Zero;
            _statsMaxTickPause = TimeSpan.Zero;
            _statsPauseStarted = paused;
            _statsSentBytes = 0;
            _statsStarted = Stopwatch.GetTimestamp();
            _statsCpuStarted = cpu;
            _statsAllocatedStarted = allocated;
        }
    }
}
