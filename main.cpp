#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <ctime>
#include <sstream>
#include <string>
#include <functional>

using namespace std;
namespace fs = filesystem;

int nextCommitId = 1;
vector<pair<string, string>> stagingArea;

string computeHash(string filename) {
    ifstream file(filename, ios::binary);
    if (!file) return "";
    stringstream buffer;
    buffer << file.rdbuf();
    string content = buffer.str();
    size_t h = hash<string>{}(content);
    return to_string(h);
}

void initRepository() {
    string repo = ".mygit";
    if (!fs::exists(repo)) {
        fs::create_directory(repo);
        fs::create_directory(repo + "/objects");
        fs::create_directory(repo + "/commits");
        fs::create_directory(repo + "/branches");

        ofstream head(".mygit/HEAD");
        head << "main";
        head.close();

        ofstream mainBranch(".mygit/branches/main");
        mainBranch << "0";
        mainBranch.close();

        cout << "Repository initialized on branch 'main'\n";
    } else {
        cout << "Repository already exists\n";
    }
}

void stageFile(string filename) {
    if (!fs::exists(filename)) {
        cout << "File does not exist\n";
        return;
    }

    string hashValue = computeHash(filename);
    string dest = ".mygit/objects/" + hashValue;

    if (!fs::exists(dest)) { 
        ifstream src(filename, ios::binary);
        ofstream dst(dest, ios::binary);
        dst << src.rdbuf();
    }

    stagingArea.push_back({filename, hashValue});
    cout << "Staged " << filename << "\n";
}

void createCommit(string message) {
    if (stagingArea.empty()) {
        cout << "Nothing to commit, staging area is empty\n";
        return;
    }

    ifstream headFile(".mygit/HEAD");
    string branch;
    getline(headFile, branch);
    headFile.close();

    string commitFile = ".mygit/commits/commit_" + to_string(nextCommitId) + ".txt";
    ofstream out(commitFile);

    time_t now = time(0);
    out << "Commit ID: " << nextCommitId << "\n";
    out << "Branch: " << branch << "\n";
    out << "Message: " << message << "\n";
    out << "Timestamp: " << ctime(&now);
    out << "Files:\n";
    for (auto &f : stagingArea) {
        out << f.first << " -> " << f.second << "\n";
    }
    out.close();

    ofstream branchFile(".mygit/branches/" + branch);
    branchFile << nextCommitId;
    branchFile.close();

    cout << "Commit " << nextCommitId << " created on branch '" << branch << "'\n";
    stagingArea.clear();
    nextCommitId++;
}

void showLog() {
    cout << "Commit History:\n";
    for (int i = 1;; i++) {
        string commitFile = ".mygit/commits/commit_" + to_string(i) + ".txt";
        if (!fs::exists(commitFile)) break;
        ifstream in(commitFile);
        cout << "--------------------------\n";
        cout << in.rdbuf();
    }
}

void restoreFile(string filename, int commitNum) {
    string commitFile = ".mygit/commits/commit_" + to_string(commitNum) + ".txt";
    if (!fs::exists(commitFile)) {
        cout << "Commit " << commitNum << " not found\n";
        return;
    }

    ifstream in(commitFile);
    string line, fileHash;
    bool found = false;

    while (getline(in, line)) {
        if (line.find(filename + " -> ") != string::npos) {
            fileHash = line.substr(line.find("->") + 3);
            found = true;
            break;
        }
    }

    if (!found) {
        cout << "File not found in commit " << commitNum << "\n";
        return;
    }

    string src = ".mygit/objects/" + fileHash;
    ifstream obj(src, ios::binary);
    ofstream out(filename, ios::binary);
    out << obj.rdbuf();
    cout << "Restored " << filename << " from commit " << commitNum << "\n";
}

void createBranch(string branchName) {
    string branchFile = ".mygit/branches/" + branchName;
    if (fs::exists(branchFile)) {
        cout << "Branch already exists\n";
        return;
    }

    ifstream headFile(".mygit/HEAD");
    string currentBranch;
    getline(headFile, currentBranch);
    headFile.close();

    ifstream branchIn(".mygit/branches/" + currentBranch);
    string lastCommit;
    getline(branchIn, lastCommit);
    branchIn.close();

    ofstream newBranch(branchFile);
    newBranch << lastCommit;
    newBranch.close();

    cout << "Branch '" << branchName << "' created at commit " << lastCommit << "\n";
}

void switchBranch(string branchName) {
    string branchFile = ".mygit/branches/" + branchName;
    if (!fs::exists(branchFile)) {
        cout << "Branch does not exist\n";
        return;
    }

    ofstream headFile(".mygit/HEAD");
    headFile << branchName;
    headFile.close();

    cout << "Switched to branch '" << branchName << "'\n";
}

void diffFiles(string filename, int commitA, int commitB) {
    auto getFileHash = [&](int commitNum) -> string {
        string commitFile = ".mygit/commits/commit_" + to_string(commitNum) + ".txt";
        if (!fs::exists(commitFile)) return "";
        ifstream in(commitFile);
        string line;
        while (getline(in, line)) {
            if (line.find(filename + " -> ") != string::npos) {
                return line.substr(line.find("->") + 3);
            }
        }
        return "";
    };

    string hashA = getFileHash(commitA);
    string hashB = getFileHash(commitB);

    if (hashA.empty() || hashB.empty()) {
        cout << "File not found in one of the commits\n";
        return;
    }

    string fileA = ".mygit/objects/" + hashA;
    string fileB = ".mygit/objects/" + hashB;

    ifstream fa(fileA), fb(fileB);
    vector<string> linesA, linesB;
    string line;

    while (getline(fa, line)) linesA.push_back(line);
    while (getline(fb, line)) linesB.push_back(line);

    cout << "Diff between commit " << commitA << " and " << commitB << " for file " << filename << ":\n";

    size_t i = 0, j = 0;
    while (i < linesA.size() || j < linesB.size()) {
        if (i < linesA.size() && j < linesB.size()) {
            if (linesA[i] == linesB[j]) {
                cout << "  " << linesA[i] << "\n";
                i++; j++;
            } else {
                cout << "- " << linesA[i] << "\n";
                cout << "+ " << linesB[j] << "\n";
                i++; j++;
            }
        } else if (i < linesA.size()) {
            cout << "- " << linesA[i++] << "\n";
        } else if (j < linesB.size()) {
            cout << "+ " << linesB[j++] << "\n";
        }
    }
}

int main() {
    int choice, commitNumA, commitNumB;
    string filename, message, branchName;

    while (true) {
        cout << "\n========================\n";
        cout << "Git-lite in C++\n";
        cout << "1. Init repo\n";
        cout << "2. Stage file\n";
        cout << "3. Commit\n";
        cout << "4. Show log\n";
        cout << "5. Restore file\n";
        cout << "6. Create branch\n";
        cout << "7. Switch branch\n";
        cout << "8. Diff file\n";
        cout << "9. Exit\n";
        cout << "Choose: ";
        cin >> choice;

        switch (choice) {
            case 1: initRepository(); break;
            case 2: cout << "Enter filename: "; cin >> filename; stageFile(filename); break;
            case 3: cout << "Enter commit message: "; cin.ignore(); getline(cin, message); createCommit(message); break;
            case 4: showLog(); break;
            case 5: cout << "Enter filename: "; cin >> filename; cout << "Enter commit ID: "; cin >> commitNumA; restoreFile(filename, commitNumA); break;
            case 6: cout << "Enter new branch name: "; cin >> branchName; createBranch(branchName); break;
            case 7: cout << "Enter branch name: "; cin >> branchName; switchBranch(branchName); break;
            case 8: cout << "Enter filename: "; cin >> filename; cout << "Commit A: "; cin >> commitNumA; cout << "Commit B: "; cin >> commitNumB; diffFiles(filename, commitNumA, commitNumB); break;
            case 9: return 0;
            default: cout << "Invalid choice\n";
        }
    }
}
