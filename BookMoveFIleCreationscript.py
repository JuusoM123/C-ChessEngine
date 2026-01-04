import requests
import zipfile
import io
import os

# The list of players from PGN Mentor
players = [
    "Carlsen", "Nakamura", "Caruana", "Aronian", "Anand", 
    "Grischuk", "Kasparov", "Karpov", "So", "Giri"
]

base_url = "https://www.pgnmentor.com/players/"
output_file = "grandmaster_games.txt"

def download_and_merge():
    print(f"Starting download of ~50,000 games...")
    
    with open(output_file, "w", encoding="utf-8") as master_file:
        for player in players:
            url = f"{base_url}{player}.zip"
            print(f"Downloading {player}...")
            
            try:
                # User-Agent is often required to avoid 403 Forbidden errors
                headers = {'User-Agent': 'Mozilla/5.0'}
                response = requests.get(url, headers=headers)
                
                if response.status_code == 200:
                    # Unzip the file in memory
                    with zipfile.ZipFile(io.BytesIO(response.content)) as z:
                        for filename in z.namelist():
                            if filename.endswith(".pgn"):
                                with z.open(filename) as pgn_file:
                                    # Write content to the master text file
                                    master_file.write(pgn_file.read().decode("utf-8", errors="ignore"))
                                    master_file.write("\n\n") # Ensure separation between files
                    print(f"  Successfully added {player}")
                else:
                    print(f"  Failed to download {player} (Status: {response.status_code})")
                    
            except Exception as e:
                print(f"  Error processing {player}: {e}")

    print("-" * 30)
    print(f"Done! All games merged into: {os.path.abspath(output_file)}")

if __name__ == "__main__":
    download_and_merge()