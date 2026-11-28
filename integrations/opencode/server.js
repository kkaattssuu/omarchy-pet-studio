import { createConnection } from "node:net";
import { join } from "node:path";

function send(session, activity) {
    const runtime = process.env.XDG_RUNTIME_DIR;
    if (!runtime)
        return Promise.resolve();
    return new Promise((resolve) => {
        const socket = createConnection(join(runtime, "omarchy-pet-studio.sock"));
        socket.setTimeout(150, () => socket.destroy());
        socket.on("error", () => socket.destroy());
        socket.once("close", resolve);
        socket.once("connect", () => {
            socket.end(JSON.stringify({ session: `opencode:${session}`, activity }) + "\n");
        });
    });
}

const lifecycle = new Map([
    ["session.execution.started", "working"],
    ["session.execution.succeeded", "complete"],
    ["session.execution.failed", "failed"],
    ["session.execution.interrupted", "clear"],
    ["session.deleted", "clear"],
]);
const requests = new Map([
    ["permission.asked", ["permission", true]],
    ["permission.replied", ["permission", false]],
    ["form.created", ["form", true]],
    ["form.replied", ["form", false]],
    ["form.cancelled", ["form", false]],
]);

export default {
    id: "omarchy-pet-studio-activity",
    setup(ctx) {
        if (typeof ctx.event?.subscribe !== "function")
            return;

        const controller = new AbortController();
        const pending = new Map();
        const owners = new Map();

        async function consume() {
            for await (const { type, data } of ctx.event.subscribe({ signal: controller.signal })) {
                if (controller.signal.aborted)
                    break;

                if (lifecycle.has(type) && typeof data?.sessionID === "string") {
                    const { sessionID } = data;
                    for (const id of pending.get(sessionID) ?? [])
                        owners.delete(id);
                    pending.delete(sessionID);
                    await send(sessionID, lifecycle.get(type));
                    continue;
                }

                const request = requests.get(type);
                if (!request)
                    continue;
                const [kind, opened] = request;
                const details = data?.form ?? data;
                const requestID = details?.id ?? details?.requestID ?? details?.permissionID ?? details?.formID;
                if (typeof requestID !== "string")
                    continue;
                const key = `${kind}:${requestID}`;
                const session = opened ? details.sessionID : owners.get(key);
                if (typeof session !== "string" || session === "global")
                    continue;

                const waiting = pending.get(session) ?? new Set();
                if (opened) {
                    waiting.add(key);
                    pending.set(session, waiting);
                    owners.set(key, session);
                    await send(session, "waiting");
                } else {
                    owners.delete(key);
                    waiting.delete(key);
                    if (!waiting.size) {
                        pending.delete(session);
                        await send(session, "working");
                    }
                }
            }
        }

        const consuming = consume().catch(() => {});
        return async () => {
            controller.abort();
            await consuming;
        };
    },
};
