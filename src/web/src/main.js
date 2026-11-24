
import "./style.css";
import { supabase } from "./supabase.js";


function updateTableStatus(data) {
  const isOccupied = data.status === "occupied";

  document.querySelector("#table-status").innerHTML = `
    <div class="status-indicator ${isOccupied ? "occupied" : "free"}">
      ${isOccupied ? "OCCUPIED" : "FREE"}
    </div>
    <p>Last update: ${new Date(data.updated_at).toLocaleString()}</p>
  `;
}

function subscribeToTableChanges() {
  supabase
    .channel("foosball-status")
    .on(
      "postgres_changes",
      {
        event: "UPDATE",
        schema: "public",
        table: "foosball_table_status",
        filter: "table_id=eq.foosball"
      },
      (payload) => {
        console.log("Realtime update:", payload.new);
        updateTableStatus(payload.new);
      }
    )
    .subscribe((status) => {
      console.log("Realtime subscription:", status);
    });
}


async function loadTableStatus() {
  const { data, error } = await supabase
    .from("foosball_table_status")
    .select("*")
    .eq("table_id", "foosball")
    .single();

  if (error) {
    console.error("Supabase error:", error);
    return;
  }

  const isOccupied = data.status === "occupied";

  document.querySelector("#table-status").innerHTML = `
    <div class="status-indicator ${isOccupied ? "occupied" : "free"}">
      ${isOccupied ? "OCCUPIED" : "FREE"}
    </div>
    <p>Last update: ${new Date(data.updated_at).toLocaleString()}</p>
  `;
}

document.querySelector("#app").innerHTML = `
  <main class="container">
    <h1>TableBooker</h1>
    <div class="status-card">
      <p class="label">FOOSBALL TABLE</p>
      <div id="table-status">
        <h2>Connecting to Supabase...</h2>
      </div>
    </div>
  </main>
`;

subscribeToTableChanges();
loadTableStatus();