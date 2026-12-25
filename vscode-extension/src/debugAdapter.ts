import {
    LoggingDebugSession,
    InitializedEvent,
    TerminatedEvent,
    OutputEvent,
    Thread,
    StackFrame,
    Scope,
    Source,
    Breakpoint,
    Handles
} from '@vscode/debugadapter';
import { DebugProtocol } from '@vscode/debugprotocol';
import * as fs from 'fs';
import * as path from 'path';
import { findTool } from './findTool';
import { execFile, spawn, ChildProcessWithoutNullStreams } from 'child_process';

interface LaunchRequestArguments extends DebugProtocol.LaunchRequestArguments {
    program: string;
    stopOnEntry?: boolean;
    allowFiles?: boolean;
    /** Path to the `hosc` CLI executable. Defaults to build/cmake/bin/hosc[.exe] under the workspace. */
    hoscExecutable?: string;
    frameworkExecutable?: string;
    workspaceRoot?: string;
    cwd?: string;
    trace?: boolean;
}

// Mã màu ANSI cho Debug Console (VS Code render được escape code chuẩn)
const Color = {
    reset: '\x1b[0m',
    red: '\x1b[31m',
    green: '\x1b[32m',
    yellow: '\x1b[33m',
    cyan: '\x1b[36m',
    gray: '\x1b[90m',
    bold: '\x1b[1m'
};

function colorize(text: string, color: string): string {
    return `${color}${text}${Color.reset}`;
}

export class HOSCDebugSession extends LoggingDebugSession {
    private static THREAD_ID = 1;

    private breakpointsByFile: Map<string, DebugProtocol.Breakpoint[]> = new Map();
    private isRunning = false;
    private programPath: string = '';
    private variableHandles = new Handles<string>();
    private hoscExecutable: string = '';
    private frameworkExecutable: string = '';
    private workingDir: string = '';
    private allowFiles = false;
    private childProcess?: ChildProcessWithoutNullStreams;

    public constructor() {
        super();
        this.setDebuggerLinesStartAt1(true);
        this.setDebuggerColumnsStartAt1(false);
    }

    protected initializeRequest(
        response: DebugProtocol.InitializeResponse,
        args: DebugProtocol.InitializeRequestArguments
    ): void {
        response.body = response.body || {};
        response.body.supportsConfigurationDoneRequest = true;
        response.body.supportsEvaluateForHovers = false;
        response.body.supportsStepBack = false;
        response.body.supportsGotoTargetsRequest = false;
        response.body.supportsHitConditionalBreakpoints = false;
        response.body.supportsConditionalBreakpoints = false;
        response.body.supportsLogPoints = false;
        response.body.supportsModulesRequest = false;

        this.sendResponse(response);
        this.sendEvent(new InitializedEvent());
    }

    protected launchRequest(
        response: DebugProtocol.LaunchResponse,
        args: LaunchRequestArguments
    ): void {
        this.programPath = args.program;
        this.workingDir = args.cwd || path.dirname(this.programPath);
        this.allowFiles = args.allowFiles === true;

        const root = args.workspaceRoot || this.workingDir;
        this.hoscExecutable = findTool('hosc', root, args.hoscExecutable);
        if (args.frameworkExecutable?.trim()) {
            this.frameworkExecutable = findTool('hosc_framework', root, args.frameworkExecutable);
        } else {
            const frameworkName = process.platform === 'win32' ? 'hosc_framework.exe' : 'hosc_framework';
            const siblingFramework = path.join(path.dirname(this.hoscExecutable), frameworkName);
            this.frameworkExecutable = fs.existsSync(siblingFramework)
                ? siblingFramework
                : findTool('hosc_framework', root);
        }

        if (!this.programPath) {
            response.success = false;
            response.message = colorize('Program path is required', Color.red);
            this.sendResponse(response);
            return;
        }

        if (!fs.existsSync(this.programPath)) {
            response.success = false;
            response.message = colorize(`Program not found: ${this.programPath}`, Color.red);
            this.sendResponse(response);
            return;
        }

        this.sendResponse(response);
        this.runProgram();
    }

    protected disconnectRequest(
        response: DebugProtocol.DisconnectResponse,
        args: DebugProtocol.DisconnectArguments
    ): void {
        this.terminateDebugSession();
        this.sendResponse(response);
    }

    protected setBreakPointsRequest(
        response: DebugProtocol.SetBreakpointsResponse,
        args: DebugProtocol.SetBreakpointsArguments
    ): void {
        const filePath = args.source.path as string;
        const clientLines = args.lines || [];

        const actualBreakpoints: DebugProtocol.Breakpoint[] = clientLines.map((line: number) => {
            const bp = new Breakpoint(false, line) as DebugProtocol.Breakpoint;
            return bp;
        });

        this.breakpointsByFile.set(filePath, actualBreakpoints);

        this.sendEvent(new OutputEvent(
            colorize(`Breakpoints are not supported in ${path.basename(filePath)}\n`, Color.yellow),
            'console'
        ));

        response.body = {
            breakpoints: actualBreakpoints
        };
        this.sendResponse(response);
    }

    protected threadsRequest(response: DebugProtocol.ThreadsResponse): void {
        response.body = {
            threads: [
                new Thread(HOSCDebugSession.THREAD_ID, "HOSC Thread")
            ]
        };
        this.sendResponse(response);
    }

    protected stackTraceRequest(
        response: DebugProtocol.StackTraceResponse,
        args: DebugProtocol.StackTraceArguments
    ): void {
        const startFrame = typeof args.startFrame === 'number' ? args.startFrame : 0;
        const maxLevels = typeof args.levels === 'number' ? args.levels : 100;

        const stackFrames: StackFrame[] = [
            new StackFrame(0, 'main', new Source(path.basename(this.programPath), this.programPath), 1, 1)
        ];

        response.body = {
            stackFrames: stackFrames.slice(startFrame, startFrame + maxLevels),
            totalFrames: stackFrames.length
        };
        this.sendResponse(response);
    }

    protected scopesRequest(
        response: DebugProtocol.ScopesResponse,
        args: DebugProtocol.ScopesArguments
    ): void {
        const scopes: Scope[] = [
            new Scope("Locals", this.variableHandles.create("locals"), false),
            new Scope("Globals", this.variableHandles.create("globals"), true)
        ];

        response.body = {
            scopes: scopes
        };
        this.sendResponse(response);
    }

    protected variablesRequest(
        response: DebugProtocol.VariablesResponse,
        args: DebugProtocol.VariablesArguments
    ): void {
        const variables: DebugProtocol.Variable[] = [];

        response.body = {
            variables: variables
        };
        this.sendResponse(response);
    }

    protected continueRequest(
        response: DebugProtocol.ContinueResponse,
        args: DebugProtocol.ContinueArguments
    ): void {
        response.body = {
            allThreadsContinued: false
        };
        this.sendResponse(response);
    }

    protected nextRequest(
        response: DebugProtocol.NextResponse,
        args: DebugProtocol.NextArguments
    ): void {
        this.sendResponse(response);
    }

    protected stepInRequest(
        response: DebugProtocol.StepInResponse,
        args: DebugProtocol.StepInArguments
    ): void {
        this.sendResponse(response);
    }

    protected stepOutRequest(
        response: DebugProtocol.StepOutResponse,
        args: DebugProtocol.StepOutArguments
    ): void {
        this.sendResponse(response);
    }

    protected pauseRequest(
        response: DebugProtocol.PauseResponse,
        args: DebugProtocol.PauseArguments
    ): void {
        this.sendResponse(response);
    }

    protected evaluateRequest(
        response: DebugProtocol.EvaluateResponse,
        args: DebugProtocol.EvaluateArguments
    ): void {
        response.body = {
            result: 'undefined',
            variablesReference: 0
        };
        this.sendResponse(response);
    }

    private runProgram(): void {
        this.isRunning = true;
        let usesGuiApi = false;
        try {
            const source = fs.readFileSync(this.programPath, 'utf8');
            usesGuiApi = /\bgui\s*\.\s*(?:open|running|clear|rect|label|button|image|show|close|mouse_x|mouse_y|mouse_down|key|width|height)\s*\(/.test(source);
        } catch {
            // The compiler check below will report source access errors.
        }

        // H003 detects legacy framework scripts; gui.* is the modern app API
        // and must be routed directly to hosc_framework.
        execFile(this.hoscExecutable, ['check', this.programPath], { cwd: this.workingDir, timeout: 10000 },
            (_error, stdout, stderr) => {
                if (!this.isRunning) { return; }
                const isFramework = usesGuiApi || /\bH003\b/.test(`${stdout}${stderr}`);
                this.spawnRunner(isFramework ? this.frameworkExecutable : this.hoscExecutable);
            });
    }

    private spawnRunner(runner: string): void {
        const runnerArgs = ['run', this.programPath];
        if (this.allowFiles && runner === this.hoscExecutable) runnerArgs.push('--allow-files');
        this.sendEvent(new OutputEvent(colorize(`▶ ${runner} ${runnerArgs.join(' ')}\n`, Color.cyan), 'console'));
        this.childProcess = spawn(runner, runnerArgs, {
            cwd: this.workingDir
        });

        this.childProcess.stdout.on('data', (data: Buffer) => {
            this.sendEvent(new OutputEvent(data.toString(), 'stdout'));
        });

        this.childProcess.stderr.on('data', (data: Buffer) => {
            this.sendEvent(new OutputEvent(colorize(data.toString(), Color.red), 'stderr'));
        });

        this.childProcess.on('error', (err) => {
            this.sendEvent(new OutputEvent(
                colorize(`✖ Failed to start ${runner}: ${err.message}\n`, Color.red),
                'console'
            ));
            this.sendEvent(new TerminatedEvent());
            this.isRunning = false;
        });

        this.childProcess.on('close', (code) => {
            const msg = code === 0
                ? colorize(`✔ Program exited with code 0\n`, Color.green)
                : colorize(`✖ Program exited with code ${code}\n`, Color.red);
            this.sendEvent(new OutputEvent(msg, 'console'));
            this.sendEvent(new TerminatedEvent());
            this.isRunning = false;
        });
    }

    private terminateDebugSession(): void {
        this.isRunning = false;
        if (this.childProcess && !this.childProcess.killed) {
            this.childProcess.kill();
        }
    }
}

// Entry point: VS Code chạy file này như 1 process riêng (stdin/stdout làm kênh giao tiếp DAP).
// Không có dòng này thì adapter compile được nhưng không bao giờ chạy.
HOSCDebugSession.run(HOSCDebugSession);
