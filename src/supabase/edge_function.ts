
import { createClient } from "npm:@supabase/supabase-js@2";

const MAX_OCCUPIED_SECONDS = 1200;

const corsHeaders = {
  "Access-Control-Allow-Origin": "*",
  "Access-Control-Allow-Headers":
    "content-type, x-device-token, apikey, authorization",
  "Access-Control-Allow-Methods": "POST, OPTIONS",
};

function jsonResponse(body: unknown, status = 200) {
  return new Response(JSON.stringify(body), {
    status,
    headers: {
      ...corsHeaders,
      "Content-Type": "application/json",
    },
  });
}

Deno.serve(async (req: Request) => {
  if (req.method === "OPTIONS") {
    return new Response("ok", { headers: corsHeaders });
  }

  if (req.method !== "POST") {
    return jsonResponse({ error: "Method not allowed" }, 405);
  }

  const expectedToken = Deno.env.get("DEVICE_API_TOKEN");
  const receivedToken = req.headers.get("x-device-token");

  if (!expectedToken || receivedToken !== expectedToken) {
    return jsonResponse({ error: "Unauthorized" }, 401);
  }

  let parsed: unknown;

  try {
    parsed = await req.json();
  } catch {
    return jsonResponse({ error: "Invalid JSON" }, 400);
  }

  if (
    typeof parsed !== "object" ||
    parsed === null ||
    Array.isArray(parsed)
  ) {
    return jsonResponse({ error: "Invalid request body" }, 400);
  }

  const body = parsed as {
    status?: unknown;
    remaining_seconds?: unknown;
  };

  if ( body.status !== "free" && body.status !== "occupied" && body.status !== "lunch_break") {
    return jsonResponse({ error: "Invalid status" }, 400);
  }

  if (body.status === "occupied") {
    if (
      !Number.isInteger(body.remaining_seconds) ||
      (body.remaining_seconds as number) < 1 ||
      (body.remaining_seconds as number) > MAX_OCCUPIED_SECONDS
    ) {
      return jsonResponse(
        { error: "Invalid remaining_seconds" },
        400
      );
    }
  }

  const supabaseUrl = Deno.env.get("SUPABASE_URL");
  const keysJson = Deno.env.get("SUPABASE_SECRET_KEYS");

  let supabaseKey: string | undefined;

  try {
    supabaseKey = keysJson
      ? JSON.parse(keysJson).default
      : Deno.env.get("SUPABASE_SERVICE_ROLE_KEY");
  } catch {
    return jsonResponse({ error: "Server configuration error" }, 500);
  }

  if (!supabaseUrl || !supabaseKey) {
    return jsonResponse({ error: "Server configuration error" }, 500);
  }

  const supabase = createClient(supabaseUrl, supabaseKey, {
    auth: {
      autoRefreshToken: false,
      persistSession: false,
    },
  });

  const now = new Date();

  const { data: current, error: readError } = await supabase
    .from("foosball_table_status")
    .select("status")
    .eq("table_id", "foosball")
    .maybeSingle();

  if (readError) {
    console.error("Database read failed:", readError.message);
    return jsonResponse({ error: "Database error" }, 500);
  }

  if (!current) {
    return jsonResponse({ error: "Table not found" }, 404);
  }

  const statusChanged = current.status !== body.status;

  const occupiedTill =
    body.status === "occupied"
      ? new Date(
          now.getTime() +
          (body.remaining_seconds as number) * 1000
        ).toISOString()
      : null;

  const nowIso = now.toISOString();

  const { error: updateError } = await supabase
    .from("foosball_table_status")
    .update({
      status: body.status,
      occupied_till: occupiedTill,
      last_seen: nowIso,
      ...(statusChanged ? { updated_at: nowIso } : {}),
    })
    .eq("table_id", "foosball");

  if (updateError) {
    console.error("Database update failed:", updateError.message);
    return jsonResponse({ error: "Database update failed" }, 500);
  }

  return jsonResponse({
    ok: true,
    table_id: "foosball",
    status: body.status,
    status_changed: statusChanged,
    occupied_till: occupiedTill,
    last_seen: nowIso,
  });
});
