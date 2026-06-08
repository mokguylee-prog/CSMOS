import SwiftUI
import UniformTypeIdentifiers

struct ContentView: View {
    @StateObject private var deviceManager = USBDeviceManager()
    @StateObject private var writer = DiskWriter()
    @State private var selectedDevice: USBDevice?
    @State private var imageURL: URL?
    @State private var showConfirmation = false
    @State private var showFilePicker = false

    var body: some View {
        VStack(spacing: 12) {
            headerView
            deviceListView
            imageSelectionView
            Spacer()
            statusView
            actionButtons
        }
        .padding()
        .alert("Confirm Write", isPresented: $showConfirmation) {
            Button("Cancel", role: .cancel) {}
            Button("Write", role: .destructive) { writer.write(imageURL: imageURL!, device: selectedDevice!) { _ in } }
        } message: {
            if let dev = selectedDevice {
                Text("This will erase all data on \(dev.name) (\(dev.bsdName), \(dev.sizeString)). Continue?")
            }
        }
        .alert("Error", isPresented: .init(get: { deviceManager.errorMessage != nil }, set: { if !$0 { deviceManager.errorMessage = nil } })) {
            Button("OK") { deviceManager.errorMessage = nil }
        } message: {
            Text(deviceManager.errorMessage ?? "")
        }
        .onAppear { deviceManager.refresh() }
    }

    private var headerView: some View {
        HStack {
            Text("CSMOS USB Writer").font(.title2).fontWeight(.semibold)
            Spacer()
            Button("Refresh", systemImage: "arrow.clockwise") { deviceManager.refresh() }
                .disabled(writer.isWriting)
        }
    }

    private var deviceListView: some View {
        VStack(alignment: .leading, spacing: 4) {
            Text("Target USB Drive").font(.headline)

            if deviceManager.isRefreshing {
                HStack { Spacer(); ProgressView("Scanning..."); Spacer() }.padding()
            } else if deviceManager.devices.isEmpty {
                HStack {
                    Spacer()
                    VStack(spacing: 8) {
                        Image(systemName: "externaldrive.badge.questionmark")
                            .font(.largeTitle).foregroundColor(.secondary)
                        Text("No removable disks found").foregroundColor(.secondary)
                        Text("Insert a USB drive and click Refresh").font(.caption).foregroundColor(.secondary)
                    }
                    Spacer()
                }
                .padding()
            } else {
                List(deviceManager.devices, id: \.id, selection: $selectedDevice) { device in
                    HStack {
                        Image(systemName: "externaldrive").foregroundColor(.accentColor)
                        VStack(alignment: .leading) {
                            Text(device.name).font(.body)
                            Text("\(device.bsdName) · \(device.sizeString)")
                                .font(.caption).foregroundColor(.secondary)
                        }
                    }
                    .padding(.vertical, 2)
                }
                .listStyle(.bordered(alternatesRowBackgrounds: true))
                .frame(minHeight: 140)
            }
        }
    }

    private var imageSelectionView: some View {
        HStack {
            Label(imageURL?.lastPathComponent ?? "No image selected",
                  systemImage: imageURL != nil ? "doc.fill" : "doc")
                .lineLimit(1)
                .foregroundColor(imageURL != nil ? .primary : .secondary)
            Spacer()
            Button("Browse...") { showFilePicker = true }
                .disabled(writer.isWriting)
                .fileImporter(isPresented: $showFilePicker, allowedContentTypes: [.data], allowsMultipleSelection: false) { result in
                    if case .success(let urls) = result { imageURL = urls.first }
                }
        }
        .padding(8)
        .background(Color(nsColor: .controlBackgroundColor))
        .cornerRadius(6)
    }

    private var statusView: some View {
        VStack(spacing: 4) {
            Text(writer.statusText).font(.caption).foregroundColor(.secondary)
            if writer.isWriting {
                ProgressView(value: writer.progress)
            }
        }
    }

    private var actionButtons: some View {
        HStack {
            if writer.isWriting {
                Button("Cancel", role: .cancel) {
                    writer.isWriting = false
                    writer.statusText = "Cancelled"
                }
            }
            Spacer()
            Button("Write to USB") {
                showConfirmation = true
            }
            .buttonStyle(.borderedProminent)
            .disabled(selectedDevice == nil || imageURL == nil || writer.isWriting)
        }
    }
}
