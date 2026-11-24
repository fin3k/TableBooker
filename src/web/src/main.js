
import "./style.css";
import { supabase } from "./supabase.js";



function updateTableStatus(data) {
  const isOccupied = data.status === "occupied";

  const releaseTime = data.occupied_till
    ? new Date(data.occupied_till).toLocaleTimeString("pl-PL", {
        hour: "2-digit",
        minute: "2-digit"
      })
    : null;

  document.querySelector("#table-status").innerHTML = `
    <div class="status-indicator ${isOccupied ? "occupied" : "free"}">
      ${isOccupied ? "OCCUPIED" : "FREE"}
    </div>

    ${isOccupied && releaseTime
      ? `<p>Current booking ends at: ${releaseTime}</p>`
      : ""
    }

    <p>Last update: ${new Date(data.updated_at).toLocaleString("pl-PL")}</p>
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
  updateTableStatus(data);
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